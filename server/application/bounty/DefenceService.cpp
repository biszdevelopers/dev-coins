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
#include "infrastructure/database/repositories/DefenceServiceRepository.h"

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

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}


Json::Value defenceJson(infrastructure::Transaction& transaction,
                        const dcms::infrastructure::Row& row,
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
        auto questions = infrastructure::repositories::DefenceServiceRepository::selectDefenceQuestions(transaction, item["id"].as<std::string>());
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

dcms::infrastructure::Row loadDefence(infrastructure::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& defenceId)
{
    auto rows = infrastructure::repositories::DefenceServiceRepository::query2(transaction, defenceId, organizationId);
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
            auto rows = infrastructure::repositories::DefenceServiceRepository::query3(transaction, context.member.organizationId, context.member.id, reviewer);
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
            auto submissions = infrastructure::repositories::DefenceServiceRepository::selectSubmissions(transaction, submissionId, context.member.organizationId);
            if (submissions.empty())
                throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                    "Submission not found");
            const auto& submission = submissions[0];
            if (!canReview(context, submission["reviewer_id"].as<std::string>()))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the assigned reviewer may schedule a defence");
            const std::string submissionStatus =
                submission["status"].as<std::string>();
            if (submissionStatus != "SUBMITTED" &&
                submissionStatus != "UNDER_REVIEW")
                throw web::ApiError(409, "SUBMISSION_NOT_DEFENSIBLE",
                                    "A defence can only be scheduled while the submission is under review");
            auto timing = infrastructure::repositories::DefenceServiceRepository::selectQuery5(transaction, scheduledAt);
            if (timing.empty() || !timing[0]["future"].as<bool>() ||
                !timing[0]["within_five_days"].as<bool>())
                throw web::ApiError(422, "INVALID_FIELD",
                                    "A defence is ordinarily scheduled within five days");
            auto inserted = infrastructure::repositories::DefenceServiceRepository::insertBountyDefences(transaction, context.member.organizationId, submission["bounty_id"].as<std::string>(), submissionId, submission["member_id"].as<std::string>(), context.member.id, mode, scheduledAt, notes);
            if (inserted.empty())
                throw web::ApiError(409, "DEFENCE_EXISTS",
                                    "A defence is already scheduled for this submission");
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
            auto rows = infrastructure::repositories::DefenceServiceRepository::query7(transaction, inserted[0]["id"].as<std::string>());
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
            auto inserted = infrastructure::repositories::DefenceServiceRepository::insertDefenceQuestions(transaction, context.member.organizationId, defenceId, context.member.id, question);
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
            auto question = infrastructure::repositories::DefenceServiceRepository::selectDefenceQuestions2(transaction, questionId, defenceId);
            if (question.empty())
                throw web::ApiError(404, "QUESTION_NOT_FOUND",
                                    "Question not found");
            infrastructure::repositories::DefenceServiceRepository::insertDefenceResponses(transaction, context.member.organizationId, questionId, context.member.id, response);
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
            infrastructure::repositories::DefenceServiceRepository::updateBountyDefences(transaction, defenceId, static_cast<int>(score), note);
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
            auto rows = infrastructure::repositories::DefenceServiceRepository::query12(transaction, defenceId);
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
            infrastructure::repositories::DefenceServiceRepository::updateBountyDefences2(transaction, defenceId);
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
            auto rows = infrastructure::repositories::DefenceServiceRepository::query14(transaction, defenceId);
            return defenceJson(transaction, rows[0], true);
        });
}

}  // namespace dcms::application
