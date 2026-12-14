#include "application/bounty/DefenceService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

std::string defenceSelect()
{
    return "SELECT d.id::text AS id, d.bounty_id::text AS bounty_id, "
           "d.submission_id::text AS submission_id, d.member_id::text AS member_id, "
           "participant.username AS participant, b.title AS bounty_title, "
           "d.requested_by::text AS requested_by, requester.username AS requester, "
           "d.mode, d.scheduled_at::text AS scheduled_at, d.status, d.notes, "
           "d.understanding_score, d.outcome_note, "
           "d.created_at::text AS created_at, d.completed_at::text AS completed_at "
           "FROM bounty_defences d "
           "JOIN members participant ON participant.id = d.member_id "
           "JOIN members requester ON requester.id = d.requested_by "
           "JOIN bounties b ON b.id = d.bounty_id ";
}

Json::Value defenceJson(infrastructure::Transaction& transaction,
                        const drogon::orm::Row& row,
                        bool includeQuestions)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["bounty_id"] = row["bounty_id"].as<std::string>();
    item["submission_id"] = row["submission_id"].as<std::string>();
    item["bounty_title"] = row["bounty_title"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["participant"] = row["participant"].as<std::string>();
    item["requested_by"] = row["requested_by"].as<std::string>();
    item["requester"] = row["requester"].as<std::string>();
    item["mode"] = row["mode"].as<std::string>();
    item["scheduled_at"] = nullable(row, "scheduled_at");
    item["status"] = row["status"].as<std::string>();
    item["notes"] = row["notes"].as<std::string>();
    item["understanding_score"] = row["understanding_score"].isNull()
                                      ? Json::Value::null
                                      : Json::Value(row["understanding_score"].as<int>());
    item["outcome_note"] = row["outcome_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["completed_at"] = nullable(row, "completed_at");
    if (includeQuestions)
    {
        auto questions = transaction.execSqlSync(
            "SELECT q.id::text AS id, q.question, asker.username AS asked_by, "
            "q.created_at::text AS created_at, r.response, "
            "r.created_at::text AS answered_at "
            "FROM defence_questions q "
            "JOIN members asker ON asker.id = q.asked_by "
            "LEFT JOIN defence_responses r ON r.question_id = q.id "
            "WHERE q.defence_id = $1 ORDER BY q.created_at",
            item["id"].as<std::string>());
        Json::Value items(Json::arrayValue);
        for (const auto& question : questions)
        {
            Json::Value q;
            q["id"] = question["id"].as<std::string>();
            q["question"] = question["question"].as<std::string>();
            q["asked_by"] = question["asked_by"].as<std::string>();
            q["created_at"] = question["created_at"].as<std::string>();
            q["response"] = nullable(question, "response");
            q["answered_at"] = nullable(question, "answered_at");
            items.append(q);
        }
        item["questions"] = items;
    }
    return item;
}

bool canReview(const AuthContext& context,
               const std::string& reviewerId)
{
    return context.member.hasRole("ADMIN") ||
           context.member.id == reviewerId;
}

drogon::orm::Row loadDefence(infrastructure::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& defenceId)
{
    auto rows = transaction.execSqlSync(
        defenceSelect() + "WHERE d.id = $1 AND d.organization_id = $2 FOR UPDATE",
        defenceId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "DEFENCE_NOT_FOUND", "Defence not found");
    return rows[0];
}

}  // namespace

Json::Value DefenceService::list(const AuthContext& context)
{
    const bool reviewer = context.member.hasRole("ADMIN");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                defenceSelect() +
                    "WHERE d.organization_id = $1 AND "
                    "(d.member_id = $2 OR b.reviewer_id = $2 OR $3::bool) "
                    "ORDER BY (d.status = 'SCHEDULED') DESC, d.created_at DESC "
                    "LIMIT 200",
                context.member.organizationId,
                context.member.id,
                reviewer);
            Json::Value items(Json::arrayValue);
            for (const auto& row : rows)
                items.append(defenceJson(transaction, row, true));
            Json::Value result;
            result["items"] = items;
            return result;
        });
}

Json::Value DefenceService::schedule(const AuthContext& context,
                                     const std::string& submissionId,
                                     const Json::Value& body)
{
    if (!std::regex_match(submissionId, kIdPattern))
        throw web::ApiError(404, "SUBMISSION_NOT_FOUND", "Submission not found");
    const std::string scheduledAt =
        web::requireString(body, "scheduled_at", 40);
    if (!std::regex_match(scheduledAt, kIsoTimestampPattern))
        throw web::ApiError(400, "INVALID_FIELD",
                            "scheduled_at must use ISO 8601");
    const std::string mode =
        upperCopy(web::optionalString(body, "mode", "IN_PERSON"));
    if (mode != "IN_PERSON" && mode != "REMOTE" && mode != "ASYNCHRONOUS")
        throw web::ApiError(400, "INVALID_FIELD", "invalid defence mode");
    const std::string notes = web::optionalString(body, "notes");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto submissions = transaction.execSqlSync(
                "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, "
                "s.member_id::text AS member_id, "
                "b.reviewer_id::text AS reviewer_id, b.title "
                "FROM submissions s JOIN bounties b ON b.id = s.bounty_id "
                "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE OF s",
                submissionId,
                context.member.organizationId);
            if (submissions.empty())
                throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                    "Submission not found");
            const auto& submission = submissions[0];
            if (!canReview(context, submission["reviewer_id"].as<std::string>()))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the assigned reviewer may schedule a defence");
            auto timing = transaction.execSqlSync(
                "SELECT ($1::timestamptz > now()) AS future, "
                "($1::timestamptz <= now() + interval '5 days') AS within_five_days",
                scheduledAt);
            if (timing.empty() || !timing[0]["future"].as<bool>() ||
                !timing[0]["within_five_days"].as<bool>())
                throw web::ApiError(422, "INVALID_FIELD",
                                    "A defence is ordinarily scheduled within five days");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO bounty_defences "
                "(organization_id, bounty_id, submission_id, member_id, requested_by, "
                " mode, scheduled_at, notes) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7::timestamptz, $8) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                submission["bounty_id"].as<std::string>(),
                submissionId,
                submission["member_id"].as<std::string>(),
                context.member.id,
                mode,
                scheduledAt,
                notes);
            if (inserted.empty())
                throw web::ApiError(500, "DEFENCE_FAILED",
                                    "Could not schedule the defence");
            Json::Value payload;
            payload["defence_id"] = inserted[0]["id"].as<std::string>();
            payload["submission_id"] = submissionId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "BOUNTY_DEFENCE_SCHEDULED",
                                             "bounty_defence",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                submission["member_id"].as<std::string>(),
                "DEFENCE",
                "A defence was scheduled",
                submission["title"].as<std::string>() + " on " + scheduledAt,
                "bounty_defence",
                inserted[0]["id"].as<std::string>());
            auto rows = transaction.execSqlSync(
                defenceSelect() + "WHERE d.id = $1",
                inserted[0]["id"].as<std::string>());
            return defenceJson(transaction, rows[0], true);
        });
}

Json::Value DefenceService::ask(const AuthContext& context,
                                const std::string& defenceId,
                                const Json::Value& body)
{
    if (!std::regex_match(defenceId, kIdPattern))
        throw web::ApiError(404, "DEFENCE_NOT_FOUND", "Defence not found");
    const std::string question = web::requireString(body, "question", 5000);
    if (question.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The question must be at least 10 characters");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto defence =
                loadDefence(transaction, context.member.organizationId, defenceId);
            if (!canReview(context, defence["requested_by"].as<std::string>()))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the reviewer may ask defence questions");
            if (defence["status"].as<std::string>() != "SCHEDULED")
                throw web::ApiError(409, "DEFENCE_NOT_SCHEDULED",
                                    "The defence is not open");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO defence_questions "
                "(organization_id, defence_id, asked_by, question) "
                "VALUES ($1, $2, $3, $4) RETURNING id::text AS id",
                context.member.organizationId,
                defenceId,
                context.member.id,
                question);
            Json::Value payload;
            payload["defence_id"] = defenceId;
            payload["question_id"] = inserted[0]["id"].as<std::string>();
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "DEFENCE_QUESTION_ASKED",
                                             "bounty_defence",
                                             defenceId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                defence["member_id"].as<std::string>(),
                "DEFENCE",
                "A defence question was added",
                question,
                "bounty_defence",
                defenceId);
            Json::Value result;
            result["id"] = inserted[0]["id"].as<std::string>();
            result["question"] = question;
            return result;
        });
}

Json::Value DefenceService::respond(const AuthContext& context,
                                    const std::string& defenceId,
                                    const Json::Value& body)
{
    if (!std::regex_match(defenceId, kIdPattern))
        throw web::ApiError(404, "DEFENCE_NOT_FOUND", "Defence not found");
    const std::string questionId = web::requireString(body, "question_id", 36);
    if (!std::regex_match(questionId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid question id");
    const std::string response = web::requireString(body, "response", 10000);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto defence =
                loadDefence(transaction, context.member.organizationId, defenceId);
            if (defence["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the participant may answer defence questions");
            if (defence["status"].as<std::string>() != "SCHEDULED")
                throw web::ApiError(409, "DEFENCE_NOT_SCHEDULED",
                                    "The defence is not open");
            auto question = transaction.execSqlSync(
                "SELECT 1 FROM defence_questions WHERE id = $1 AND defence_id = $2",
                questionId,
                defenceId);
            if (question.empty())
                throw web::ApiError(404, "QUESTION_NOT_FOUND",
                                    "Question not found");
            transaction.execSqlSync(
                "INSERT INTO defence_responses "
                "(organization_id, question_id, member_id, response) "
                "VALUES ($1, $2, $3, $4) "
                "ON CONFLICT (question_id) DO UPDATE SET response = EXCLUDED.response",
                context.member.organizationId,
                questionId,
                context.member.id,
                response);
            Json::Value payload;
            payload["defence_id"] = defenceId;
            payload["question_id"] = questionId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "DEFENCE_RESPONSE_RECORDED",
                                             "bounty_defence",
                                             defenceId,
                                             payload);
            Json::Value result;
            result["defence_id"] = defenceId;
            result["question_id"] = questionId;
            result["response"] = response;
            return result;
        });
}

Json::Value DefenceService::complete(const AuthContext& context,
                                     const std::string& defenceId,
                                     const Json::Value& body)
{
    if (!std::regex_match(defenceId, kIdPattern))
        throw web::ApiError(404, "DEFENCE_NOT_FOUND", "Defence not found");
    const std::int64_t score = web::requireInt64(body, "understanding_score", 0);
    if (score > 100)
        throw web::ApiError(422, "INVALID_FIELD",
                            "understanding_score must be between 0 and 100");
    const std::string note = web::optionalString(body, "outcome_note");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto defence =
                loadDefence(transaction, context.member.organizationId, defenceId);
            if (!canReview(context, defence["requested_by"].as<std::string>()))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the reviewer may complete the defence");
            if (defence["status"].as<std::string>() != "SCHEDULED")
                throw web::ApiError(409, "DEFENCE_NOT_SCHEDULED",
                                    "The defence is not open");
            transaction.execSqlSync(
                "UPDATE bounty_defences SET status = 'COMPLETED', "
                "understanding_score = $2::int, outcome_note = $3::text, "
                "completed_at = now() WHERE id = $1",
                defenceId,
                static_cast<int>(score),
                note);
            Json::Value payload;
            payload["defence_id"] = defenceId;
            payload["understanding_score"] = static_cast<Json::Int64>(score);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "BOUNTY_DEFENCE_COMPLETED",
                                             "bounty_defence",
                                             defenceId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                defence["member_id"].as<std::string>(),
                "DEFENCE",
                "Defence record completed",
                "Understanding score: " + std::to_string(score) + ".",
                "bounty_defence",
                defenceId);
            auto rows = transaction.execSqlSync(
                defenceSelect() + "WHERE d.id = $1", defenceId);
            return defenceJson(transaction, rows[0], true);
        });
}

Json::Value DefenceService::decline(const AuthContext& context,
                                    const std::string& defenceId)
{
    if (!std::regex_match(defenceId, kIdPattern))
        throw web::ApiError(404, "DEFENCE_NOT_FOUND", "Defence not found");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto defence =
                loadDefence(transaction, context.member.organizationId, defenceId);
            if (defence["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the participant may decline the defence");
            if (defence["status"].as<std::string>() != "SCHEDULED")
                throw web::ApiError(409, "DEFENCE_NOT_SCHEDULED",
                                    "The defence is not open");
            transaction.execSqlSync(
                "UPDATE bounty_defences SET status = 'DECLINED', "
                "understanding_score = 0, outcome_note = "
                "'Participant declined the required defence.', completed_at = now() "
                "WHERE id = $1",
                defenceId);
            Json::Value payload;
            payload["defence_id"] = defenceId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "BOUNTY_DEFENCE_DECLINED",
                                             "bounty_defence",
                                             defenceId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                defence["requested_by"].as<std::string>(),
                "DEFENCE",
                "Defence declined",
                defence["bounty_title"].as<std::string>(),
                "bounty_defence",
                defenceId);
            auto rows = transaction.execSqlSync(
                defenceSelect() + "WHERE d.id = $1", defenceId);
            return defenceJson(transaction, rows[0], true);
        });
}

}  // namespace dcms::application
