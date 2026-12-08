#include "application/bounty/BountyService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Field.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

#include "application/auth/AuthContext.h"
#include "application/archive/ArchiveService.h"
#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/progression/XpPolicy.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

using drogon::orm::Field;
using drogon::orm::Row;
using drogon::orm::Transaction;
using infrastructure::Database;

const std::set<std::string> kBountyStatuses = {
    "DRAFT",     "OPEN",     "CLAIMED",  "SUBMITTED",
    "UNDER_REVIEW", "ACCEPTED", "REVISION_REQUESTED", "REJECTED",
    "CANCELLED"};
const std::set<std::string> kDifficulties = {
    "INTRO", "STANDARD", "ADVANCED", "EXPERT"};
const std::set<std::string> kDecisions = {
    "ACCEPTED", "REVISION_REQUESTED", "REJECTED"};

bool hasAnyPrivilegedRole(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("DMC_MEMBER") ||
           context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("AUDITOR") ||
           context.member.hasRole("BOUNTY_REVIEWER");
}

void requireUuid(const std::string& value, const std::string& field)
{
    bool valid = value.size() == 36;
    for (std::size_t index = 0; valid && index < value.size(); ++index)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
            valid = value[index] == '-';
        else
            valid = std::isxdigit(
                        static_cast<unsigned char>(value[index])) != 0;
    }
    if (!valid)
        throw web::ApiError(400,
                            "INVALID_PARAMETER",
                            field + " must be a UUID");
}

void validateStatusFilter(const std::string& status)
{
    if (!status.empty() && kBountyStatuses.find(status) ==
                               kBountyStatuses.end())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "status is not a valid bounty status");
}

Json::Value money(std::int64_t amount)
{
    return Json::Value(static_cast<Json::Int64>(amount));
}

Json::Value nullableText(const Field& field)
{
    if (field.isNull())
        return Json::Value::null;
    return Json::Value(field.as<std::string>());
}

Json::Value parseJsonObject(const std::string& text)
{
    if (text.empty())
        return Json::Value(Json::objectValue);
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        return Json::Value(Json::objectValue);
    return value;
}

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    builder["commentStyle"] = "None";
    return Json::writeString(builder, value);
}

std::string rewardClassForMinor(std::int64_t rewardMinor)
{
    const std::int64_t dc = rewardMinor / 100;
    if (dc < 100)
        return "MICRO";
    if (dc < 250)
        return "ROUTINE";
    if (dc < 600)
        return "SUBSTANTIAL";
    if (dc < 1200)
        return "ADVANCED";
    if (dc < 2500)
        return "STRATEGIC";
    return "EXCEPTIONAL";
}

Json::Value defaultRubric()
{    Json::Value criteria{Json::arrayValue};
    const struct
    {
        const char* name;
        int weight;
    } defaults[] = {{"Functional correctness", 30},
                    {"Technical understanding", 25},
                    {"Testing", 20},
                    {"Maintainability", 15},
                    {"Collaboration", 10}};
    for (const auto& entry : defaults)
    {
        Json::Value criterion;
        criterion["name"] = entry.name;
        criterion["weight"] = entry.weight;
        criteria.append(criterion);
    }
    Json::Value rubric;
    rubric["criteria"] = criteria;
    return rubric;
}

Json::Value validateRubric(const Json::Value& body)
{
    if (!body.isMember("rubric") || body["rubric"].isNull())
        return defaultRubric();
    const auto& rubric = body["rubric"];
    if (!rubric.isObject())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "rubric must be a JSON object");
    if (rubric.empty())
        return defaultRubric();
    if (!rubric.isMember("criteria") || !rubric["criteria"].isArray())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "rubric.criteria must be an array");
    const auto& criteria = rubric["criteria"];
    if (criteria.empty())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "rubric.criteria may not be empty");
    for (const auto& criterion : criteria)
    {
        if (!criterion.isObject())
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "each rubric criterion must be an object");
        if (!criterion.isMember("name") ||
            !criterion["name"].isString() ||
            criterion["name"].asString().empty() ||
            criterion["name"].asString().size() > 200)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "rubric criterion name is required");
        const auto& weight = criterion["weight"];
        if ((weight.type() != Json::intValue &&
             weight.type() != Json::uintValue) ||
            weight.asInt() <= 0 || weight.asInt() > 10000)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "rubric criterion weight must be a positive "
                                "integer");
    }
    return rubric;
}

Json::Value validateScores(const Json::Value& body)
{
    if (!body.isMember("scores") || body["scores"].isNull())
        return Json::Value(Json::objectValue);
    if (!body["scores"].isObject())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores must be a JSON object");
    const Json::Value& scores = body["scores"];
    if (scores.size() > 25)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores may contain at most 25 criteria");
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    if (Json::writeString(builder, scores).size() > 8192)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores must serialise to at most 8 KB");
    for (const auto& name : scores.getMemberNames())
    {
        if (name.size() > 100)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "score criteria names must be at most 100 characters");
        const Json::Value& value = scores[name];
        if (!value.isInt64() && !value.isDouble())
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "score values must be numbers");
    }
    return scores;
}

void validateDeadlineFormat(const std::string& deadline)
{
    if (deadline.empty())
        return;
    static const std::regex pattern(
        R"(^\d{4}-\d{2}-\d{2}([T ]\d{2}:\d{2}(:\d{2}(\.\d+)?)?(Z|[+-]\d{2}:?\d{2})?)?$)");
    if (!std::regex_match(deadline, pattern))
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "deadline must be an ISO-8601 timestamp");
}

std::string bountySelect()
{
    std::string sql =
        "SELECT b.id::text AS id, b.title, b.description, b.objective, "
        "b.deliverables, b.acceptance_criteria, b.category, b.difficulty, "
        "b.reward_min, b.reward_max, ";
    sql += web::sqlUtc("b.deadline");
    sql +=
        " AS deadline, b.reviewer_id::text AS reviewer_id, "
        "reviewer.username AS reviewer_username, "
        "b.envelope_id::text AS envelope_id, b.status, "
        "b.rubric::text AS rubric, b.claimed_by::text AS claimed_by, "
        "claimant.username AS claimed_by_username, ";
    sql += web::sqlUtc("b.claimed_at");
    sql +=
        " AS claimed_at, b.created_by::text AS created_by, "
        "creator.username AS creator_username, ";
    sql += web::sqlUtc("b.created_at");
    sql +=
        " AS created_at "
        "FROM bounties b "
        "LEFT JOIN members reviewer ON reviewer.id = b.reviewer_id "
        "  AND reviewer.organization_id = b.organization_id "
        "LEFT JOIN members claimant ON claimant.id = b.claimed_by "
        "  AND claimant.organization_id = b.organization_id "
        "JOIN members creator ON creator.id = b.created_by "
        "  AND creator.organization_id = b.organization_id ";
    return sql;
}

Json::Value bountyJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["objective"] = row["objective"].as<std::string>();
    item["deliverables"] = row["deliverables"].as<std::string>();
    item["acceptance_criteria"] =
        row["acceptance_criteria"].as<std::string>();
    item["category"] = row["category"].as<std::string>();
    item["difficulty"] = row["difficulty"].as<std::string>();
    item["reward_min"] = money(row["reward_min"].as<std::int64_t>());
    item["reward_max"] = money(row["reward_max"].as<std::int64_t>());
    item["deadline"] = nullableText(row["deadline"]);
    item["reviewer_id"] = nullableText(row["reviewer_id"]);
    item["reviewer_username"] = nullableText(row["reviewer_username"]);
    item["envelope_id"] = nullableText(row["envelope_id"]);
    item["status"] = row["status"].as<std::string>();
    item["rubric"] = parseJsonObject(row["rubric"].as<std::string>());
    item["claimed_by"] = nullableText(row["claimed_by"]);
    item["claimed_by_username"] =
        nullableText(row["claimed_by_username"]);
    item["claimed_at"] = nullableText(row["claimed_at"]);
    item["created_by"] = row["created_by"].as<std::string>();
    item["created_by_username"] = row["creator_username"].as<std::string>();
    item["created_at"] = nullableText(row["created_at"]);
    return item;
}

Json::Value submissionJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["bounty_id"] = row["bounty_id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["member_username"] = row["member_username"].as<std::string>();
    item["content"] = row["content"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = nullableText(row["created_at"]);
    return item;
}

Json::Value loadBountyDetail(Transaction& transaction,
                             const AuthContext& context,
                             const std::string& bountyId)
{
    auto rows = transaction.execSqlSync(
        bountySelect() + "WHERE b.organization_id = $1 AND b.id = $2",
        context.member.organizationId,
        bountyId);
    if (rows.empty())
        throw web::ApiError(404, "BOUNTY_NOT_FOUND", "Bounty not found");

    std::string submissionSql =
        "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, "
        "s.member_id::text AS member_id, m.username AS member_username, "
        "s.content, s.status, ";
    submissionSql += web::sqlUtc("s.created_at");
    submissionSql +=
        " AS created_at FROM submissions s "
        "JOIN members m ON m.id = s.member_id "
        "  AND m.organization_id = s.organization_id "
        "WHERE s.organization_id = $1 AND s.bounty_id = $2 ";
    if (!hasAnyPrivilegedRole(context))
        submissionSql += "AND s.member_id = $3 ";
    submissionSql += "ORDER BY s.created_at DESC";

    drogon::orm::Result submissions =
        hasAnyPrivilegedRole(context)
            ? transaction.execSqlSync(submissionSql,
                                      context.member.organizationId,
                                      bountyId)
            : transaction.execSqlSync(submissionSql,
                                      context.member.organizationId,
                                      bountyId,
                                      context.member.id);

    Json::Value items{Json::arrayValue};
    for (const auto& row : submissions)
        items.append(submissionJson(row));

    Json::Value detail;
    detail["bounty"] = bountyJson(rows[0]);
    detail["submissions"] = items;
    return detail;
}

std::string resolveReviewer(Transaction& transaction,
                            const AuthContext& context,
                            const Json::Value& body)
{
    const std::string username =
        web::optionalString(body, "reviewer_username");
    if (username.empty())
        return context.member.id;

    auto rows = transaction.execSqlSync(
        "SELECT m.id::text AS id, "
        "EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
        "        AND r.role_code IN ('BOUNTY_REVIEWER', 'ADMIN')) "
        "        AS can_review "
        "FROM members m "
        "WHERE m.organization_id = $1 AND lower(m.username) = lower($2) "
        "AND m.status = 'ACTIVE' AND m.is_system = false",
        context.member.organizationId,
        username);
    if (rows.empty() || !rows[0]["can_review"].as<bool>())
        throw web::ApiError(422,
                            "REVIEWER_NOT_ELIGIBLE",
                            "reviewer_username must identify an active "
                            "bounty reviewer or administrator");
    return rows[0]["id"].as<std::string>();
}

struct EnvelopeState
{
    std::string id;
    std::int64_t amount{0};
    std::int64_t consumed{0};
};

EnvelopeState lockApprovedEnvelope(Transaction& transaction,
                                   const std::string& organizationId,
                                   const std::string& envelopeId,
                                   bool missingIsNoEnvelope)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text AS id, kind, status, amount, envelope_consumed "
        "FROM monetary_proposals "
        "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        envelopeId,
        organizationId);
    if (rows.empty())
    {
        if (missingIsNoEnvelope)
            throw web::ApiError(409,
                                "NO_ENVELOPE",
                                "The bounty has no approved reward envelope");
        throw web::ApiError(422,
                            "ENVELOPE_NOT_FOUND",
                            "The reward envelope was not found");
    }
    if (rows[0]["kind"].as<std::string>() != "ISSUANCE_ENVELOPE" ||
        rows[0]["status"].as<std::string>() != "APPROVED" ||
        rows[0]["amount"].isNull())
        throw web::ApiError(409,
                            "ENVELOPE_NOT_AVAILABLE",
                            "The reward envelope is not approved");

    EnvelopeState envelope;
    envelope.id = rows[0]["id"].as<std::string>();
    envelope.amount = rows[0]["amount"].as<std::int64_t>();
    envelope.consumed = rows[0]["envelope_consumed"].as<std::int64_t>();
    return envelope;
}

Json::Value reviewResult(const std::string& reviewId,
                         const std::string& submissionId,
                         const std::string& submissionStatus,
                         const std::string& bountyId,
                         const std::string& bountyStatus,
                         const std::string& rewardGrantId,
                         const std::string& ledgerTransactionId,
                         std::int64_t rewardAmount)
{
    Json::Value result;
    result["review_id"] = reviewId;
    result["submission_id"] = submissionId;
    result["submission_status"] = submissionStatus;
    result["bounty_id"] = bountyId;
    result["bounty_status"] = bountyStatus;
    result["reward_grant_id"] = rewardGrantId.empty()
                                    ? Json::Value::null
                                    : Json::Value(rewardGrantId);
    result["ledger_transaction_id"] = ledgerTransactionId.empty()
                                          ? Json::Value::null
                                          : Json::Value(ledgerTransactionId);
    result["reward_amount"] =
        rewardAmount > 0 ? money(rewardAmount) : Json::Value::null;
    return result;
}

}  // namespace

Json::Value BountyService::listBounties(const AuthContext& context,
                                        const std::string& status,
                                        int limit,
                                        int offset)
{
    validateStatusFilter(status);

    auto rows = Database::client()->execSqlSync(
        bountySelect() +
            "WHERE b.organization_id = $1 "
            "AND ($2 = '' OR b.status = $2) "
            "ORDER BY b.created_at DESC LIMIT $3::int OFFSET $4::int",
        context.member.organizationId,
        status,
        limit,
        offset);

    Json::Value items{Json::arrayValue};
    for (const auto& row : rows)
        items.append(bountyJson(row));

    auto totals = Database::client()->execSqlSync(
        "SELECT COUNT(*) AS total FROM bounties b "
        "WHERE b.organization_id = $1 AND ($2 = '' OR b.status = $2)",
        context.member.organizationId,
        status);

    Json::Value result;
    result["items"] = items;
    result["total"] = money(totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value BountyService::bountyDetail(const AuthContext& context,
                                        const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        return loadBountyDetail(transaction, context, bountyId);
    });
}

Json::Value BountyService::createBounty(const AuthContext& context,
                                        const Json::Value& body)
{
    web::requireAnyRole(context, {"BOUNTY_REVIEWER", "ADMIN"});

    const std::string title = web::requireString(body, "title", 200);
    const std::string description =
        web::requireString(body, "description", 20000);
    const std::string objective =
        web::optionalString(body, "objective");
    const std::string deliverables =
        web::optionalString(body, "deliverables");
    const std::string acceptanceCriteria =
        web::optionalString(body, "acceptance_criteria");
    const std::string category =
        web::requireString(body, "category", 100);
    const std::string difficulty =
        web::requireString(body, "difficulty", 20);
    if (kDifficulties.find(difficulty) == kDifficulties.end())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "difficulty is not allowed");
    const std::int64_t rewardMin = web::requireInt64(body, "reward_min", 1);
    const std::int64_t rewardMax =
        web::requireInt64(body, "reward_max", rewardMin);
    if (rewardMax > 1000000000000000LL)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "reward_max exceeds the maximum supported value");
    const std::string deadline = web::optionalString(body, "deadline");
    validateDeadlineFormat(deadline);
    const std::string envelopeId =
        web::optionalString(body, "envelope_id");
    if (!envelopeId.empty())
        requireUuid(envelopeId, "envelope_id");
    const Json::Value rubric = validateRubric(body);

    return infrastructure::inTransaction([&](Transaction& transaction) {
        if (!deadline.empty())
        {
            auto deadlineCheck = transaction.execSqlSync(
                "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future",
                deadline);
            if (deadlineCheck.empty() ||
                !deadlineCheck[0]["is_future"].as<bool>())
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "deadline must be in the future");
        }

        if (!envelopeId.empty())
        {
            const EnvelopeState envelope = lockApprovedEnvelope(
                transaction,
                context.member.organizationId,
                envelopeId,
                false);
            if (envelope.amount - envelope.consumed < rewardMax)
                throw web::ApiError(422,
                                    "INSUFFICIENT_ENVELOPE",
                                    "reward_max exceeds the remaining "
                                    "envelope balance");
        }

        const std::string reviewerId =
            resolveReviewer(transaction, context, body);

        auto inserted = transaction.execSqlSync(
            "INSERT INTO bounties "
            "(organization_id, title, description, objective, deliverables, "
            " acceptance_criteria, category, difficulty, reward_min, "
            " reward_max, deadline, reviewer_id, envelope_id, status, rubric, "
            " created_by) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, "
            "        NULLIF($11, '')::timestamptz, NULLIF($12, '')::uuid, "
            "        NULLIF($13, '')::uuid, 'OPEN', $14::jsonb, $15) "
            "RETURNING id::text",
            context.member.organizationId,
            title,
            description,
            objective,
            deliverables,
            acceptanceCriteria,
            category,
            difficulty,
            rewardMin,
            rewardMax,
            deadline,
            reviewerId,
            envelopeId,
            jsonText(rubric),
            context.member.id);
        if (inserted.empty())
            throw std::runtime_error("bounty insert failed");
        const std::string bountyId =
            inserted[0]["id"].as<std::string>();

        Json::Value payload;
        payload["reward_min"] = money(rewardMin);
        payload["reward_max"] = money(rewardMax);
        payload["category"] = category;
        payload["difficulty"] = difficulty;
        payload["reviewer_id"] = reviewerId;
        payload["envelope_id"] = envelopeId.empty()
                                     ? Json::Value::null
                                     : Json::Value(envelopeId);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_CREATED",
                                         "bounty",
                                         bountyId,
                                         payload);
        return loadBountyDetail(transaction, context, bountyId);
    });
}

Json::Value BountyService::claimBounty(const AuthContext& context,
                                       const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT id::text AS id, status, reviewer_id::text AS reviewer_id, "
            "       created_by::text AS created_by "
            "FROM bounties "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            bountyId,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "BOUNTY_NOT_FOUND", "Bounty not found");
        if (rows[0]["status"].as<std::string>() != "OPEN")
            throw web::ApiError(409,
                                "BOUNTY_NOT_CLAIMABLE",
                                "Only open bounties can be claimed");

        const std::string reviewerId = rows[0]["reviewer_id"].isNull()
                                           ? ""
                                           : rows[0]["reviewer_id"]
                                                 .as<std::string>();
        if (reviewerId == context.member.id)
            throw web::ApiError(409,
                                "REVIEWER_CANNOT_CLAIM",
                                "A reviewer cannot claim their own bounty");
        if (rows[0]["created_by"].as<std::string>() == context.member.id)
            throw web::ApiError(403,
                                "CREATOR_CANNOT_CLAIM",
                                "A bounty creator cannot claim their own bounty");

        auto updated = transaction.execSqlSync(
            "UPDATE bounties "
            "SET status = 'CLAIMED', claimed_by = $3, claimed_at = now() "
            "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
            bountyId,
            context.member.organizationId,
            context.member.id);
        if (updated.empty())
            throw std::runtime_error("bounty claim update failed");

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_CLAIMED",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        return loadBountyDetail(transaction, context, bountyId);
    });
}

Json::Value BountyService::createSubmission(const AuthContext& context,
                                            const std::string& bountyId,
                                            const Json::Value& body)
{
    requireUuid(bountyId, "bounty id");
    const std::string content =
        web::requireString(body, "content", 20000);

    return infrastructure::inTransaction([&](Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT id::text AS id, status, claimed_by::text AS claimed_by "
            "FROM bounties "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            bountyId,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404, "BOUNTY_NOT_FOUND", "Bounty not found");

        const std::string status = rows[0]["status"].as<std::string>();
        if (status != "CLAIMED" && status != "REVISION_REQUESTED")
            throw web::ApiError(409,
                                "BOUNTY_NOT_ACCEPTING_SUBMISSIONS",
                                "The bounty is not accepting submissions");
        const std::string claimant = rows[0]["claimed_by"].isNull()
                                         ? ""
                                         : rows[0]["claimed_by"].as<std::string>();
        if (claimant != context.member.id)
            throw web::ApiError(403,
                                "NOT_BOUNTY_CLAIMANT",
                                "Only the member who claimed the bounty may "
                                "submit work");

        auto submission = transaction.execSqlSync(
            "INSERT INTO submissions "
            "(organization_id, bounty_id, member_id, content, status) "
            "VALUES ($1, $2, $3, $4, 'SUBMITTED') RETURNING id::text",
            context.member.organizationId,
            bountyId,
            context.member.id,
            content);
        if (submission.empty())
            throw std::runtime_error("submission insert failed");
        const std::string submissionId =
            submission[0]["id"].as<std::string>();

        auto updated = transaction.execSqlSync(
            "UPDATE bounties SET status = 'SUBMITTED' "
            "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
            bountyId,
            context.member.organizationId);
        if (updated.empty())
            throw std::runtime_error("bounty submission update failed");

        Json::Value payload;
        payload["submission_id"] = submissionId;
        payload["bounty_id"] = bountyId;
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "SUBMISSION_CREATED",
                                         "submission",
                                         submissionId,
                                         payload);
        Json::Value detail =
            loadBountyDetail(transaction, context, bountyId);
        detail["submission_id"] = submissionId;
        return detail;
    });
}

Json::Value BountyService::reviewSubmission(const AuthContext& context,
                                            const std::string& submissionId,
                                            const Json::Value& body)
{
    requireUuid(submissionId, "submission id");
    const std::int64_t totalScore =
        web::requireInt64(body, "total_score", 0);
    if (totalScore > 100)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "total_score must be between 0 and 100");
    const std::string decision =
        web::requireString(body, "decision", 40);
    if (kDecisions.find(decision) == kDecisions.end())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "decision is not allowed");
    const Json::Value scores = validateScores(body);
    const std::string comments =
        web::optionalString(body, "comments");
    if (decision == "ACCEPTED")
        web::requireVerifiedMfa(context);

    return infrastructure::inTransaction([&](Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, "
            "s.member_id::text AS member_id, "
            "s.status AS submission_status, "
            "b.reviewer_id::text AS reviewer_id "
            "FROM submissions s "
            "JOIN bounties b ON b.id = s.bounty_id "
            "WHERE s.id = $1 AND s.organization_id = $2 "
            "FOR UPDATE OF s",
            submissionId,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(404,
                                "SUBMISSION_NOT_FOUND",
                                "Submission not found");

        const std::string bountyId =
            rows[0]["bounty_id"].as<std::string>();
        const std::string memberId =
            rows[0]["member_id"].as<std::string>();
        const std::string reviewerId = rows[0]["reviewer_id"].isNull()
                                           ? ""
                                           : rows[0]["reviewer_id"]
                                                 .as<std::string>();
        if (reviewerId != context.member.id)
            throw web::ApiError(403,
                                "FORBIDDEN",
                                "Only the assigned bounty reviewer may review "
                                "this submission");
        if (memberId == context.member.id)
            throw web::ApiError(403,
                                "SELF_REVIEW_FORBIDDEN",
                                "A member may not review their own submission");
        if (rows[0]["submission_status"].as<std::string>() != "SUBMITTED")
            throw web::ApiError(409,
                                "SUBMISSION_NOT_REVIEWABLE",
                                "Only a submitted submission can be reviewed");

        auto bountyRows = transaction.execSqlSync(
            "SELECT id::text AS id, status, reward_min, reward_max, "
            "envelope_id::text AS envelope_id "
            "FROM bounties "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            bountyId,
            context.member.organizationId);
        if (bountyRows.empty())
            throw std::runtime_error("bounty disappeared during review");
        const std::int64_t rewardMin =
            bountyRows[0]["reward_min"].as<std::int64_t>();
        const std::int64_t rewardMax =
            bountyRows[0]["reward_max"].as<std::int64_t>();
        const std::string envelopeId =
            bountyRows[0]["envelope_id"].isNull()
                ? ""
                : bountyRows[0]["envelope_id"].as<std::string>();

        auto review = transaction.execSqlSync(
            "INSERT INTO reviews "
            "(organization_id, submission_id, reviewer_id, scores, "
            " total_score, decision, comments) "
            "VALUES ($1, $2, $3, $4::jsonb, $5, $6, $7) RETURNING id::text",
            context.member.organizationId,
            submissionId,
            context.member.id,
            jsonText(scores),
            static_cast<int>(totalScore),
            decision,
            comments);
        if (review.empty())
            throw std::runtime_error("review insert failed");
        const std::string reviewId = review[0]["id"].as<std::string>();

        Json::Value auditPayload;
        auditPayload["submission_id"] = submissionId;
        auditPayload["bounty_id"] = bountyId;
        auditPayload["decision"] = decision;
        auditPayload["total_score"] = static_cast<Json::Int64>(totalScore);

        if (decision == "ACCEPTED")
        {
            const std::int64_t rewardAmount =
                web::requireInt64(body, "reward_amount", 1);
            if (rewardAmount < rewardMin || rewardAmount > rewardMax)
                throw web::ApiError(422,
                                    "REWARD_OUT_OF_RANGE",
                                    "reward_amount must be within the bounty "
                                    "reward range");
            if (envelopeId.empty())
                throw web::ApiError(
                    409, "NO_ENVELOPE", "The bounty has no reward envelope");

            const EnvelopeState envelope = lockApprovedEnvelope(
                transaction,
                context.member.organizationId,
                envelopeId,
                true);
            const std::int64_t remaining =
                envelope.amount - envelope.consumed;
            if (remaining < rewardAmount)
                throw web::ApiError(409,
                                    "INSUFFICIENT_ENVELOPE",
                                    "The reward envelope has insufficient "
                                    "remaining balance");

            const std::string issuanceWallet = systemWalletId(
                transaction,
                context.member.organizationId,
                "ISSUANCE_CONTROL");
            const std::string memberWallet = memberWalletId(
                transaction,
                context.member.organizationId,
                memberId);

            LedgerTransactionSpec spec;
            spec.organizationId = context.member.organizationId;
            spec.kind = "ISSUANCE";
            spec.description = "Bounty reward grant";
            spec.referenceType = "REWARD_GRANT";
            spec.referenceId = submissionId;
            spec.createdBy = context.member.id;
            spec.postings = {{issuanceWallet, -rewardAmount},
                             {memberWallet, rewardAmount}};
            const std::string ledgerTransactionId =
                postLedgerTransaction(transaction, spec);

            auto envelopeUpdate = transaction.execSqlSync(
                "UPDATE monetary_proposals "
                "SET envelope_consumed = envelope_consumed + $3 "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                envelopeId,
                context.member.organizationId,
                rewardAmount);
            if (envelopeUpdate.empty())
                throw std::runtime_error("envelope update failed");

            auto grant = transaction.execSqlSync(
                "INSERT INTO reward_grants "
                "(organization_id, bounty_id, submission_id, member_id, "
                " amount, envelope_id, ledger_transaction_id, approved_by) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) "
                "RETURNING id::text",
                context.member.organizationId,
                bountyId,
                submissionId,
                memberId,
                rewardAmount,
                envelopeId,
                ledgerTransactionId,
                context.member.id);
            if (grant.empty())
                throw std::runtime_error("reward grant insert failed");
            const std::string grantId = grant[0]["id"].as<std::string>();

            auto submissionUpdate = transaction.execSqlSync(
                "UPDATE submissions SET status = 'ACCEPTED' "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                submissionId,
                context.member.organizationId);
            if (submissionUpdate.empty())
                throw std::runtime_error("submission acceptance failed");
            auto bountyUpdate = transaction.execSqlSync(
                "UPDATE bounties SET status = 'ACCEPTED' "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                bountyId,
                context.member.organizationId);
            if (bountyUpdate.empty())
                throw std::runtime_error("bounty acceptance failed");

            std::int64_t xpAwarded = 0;
            const auto automaticXp = domain::contributionXp(rewardAmount);
            if (automaticXp.has_value() && *automaticXp > 0)
            {
                xpAwarded = *automaticXp;
                XpService::appendEvent(transaction,
                                       context.member.organizationId,
                                       memberId,
                                       xpAwarded,
                                       0,
                                       "BOUNTY_REWARD",
                                       "Contribution award: 3 XP per DC",
                                       "REWARD_GRANT",
                                       grantId,
                                       context.member.id);
            }
            const std::string rewardClass =
                rewardClassForMinor(rewardAmount);
            const int verified =
                domain::verifiedExperienceForClass(rewardClass);
            if (verified > 0)
            {
                transaction.execSqlSync(
                    "INSERT INTO verified_experience_events "
                    "(organization_id, member_id, delta, source, "
                    " reference_type, reference_id, description) "
                    "VALUES ($1, $2, $3, $4, 'REWARD_GRANT', $5, $6)",
                    context.member.organizationId,
                    memberId,
                    static_cast<std::int64_t>(verified),
                    "BOUNTY_" + rewardClass,
                    grantId,
                    "Accepted " + rewardClass + " contribution");
                auto verifiedTotal = transaction.execSqlSync(
                    "SELECT total FROM verified_experience "
                    "WHERE organization_id = $1 AND member_id = $2",
                    context.member.organizationId,
                    memberId);
                const auto total =
                    verifiedTotal.empty()
                        ? 0
                        : verifiedTotal[0]["total"].as<std::int64_t>();
                const int level = domain::verifiedLevel(total);
                if (level >= 5)
                    ArchiveService::grantAutomaticAchievement(
                        transaction,
                        context.member.organizationId,
                        memberId,
                        "LEVEL_5",
                        std::to_string(total) + " verified experience");
                if (level >= 10)
                    ArchiveService::grantAutomaticAchievement(
                        transaction,
                        context.member.organizationId,
                        memberId,
                        "LEVEL_10",
                        std::to_string(total) + " verified experience");
            }
            ArchiveService::grantAutomaticAchievement(
                transaction,
                context.member.organizationId,
                memberId,
                "FIRST_CONTRIBUTION",
                grantId);
            ArchiveService::grantWeeklyEntitlement(
                transaction,
                context.member.organizationId,
                memberId);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                memberId,
                "BOUNTY_AWARDED",
                "Contribution accepted",
                "You received " + std::to_string(rewardAmount / 100) +
                    " DC and " + std::to_string(xpAwarded) + " earned XP.",
                "reward_grant",
                grantId);

            auditPayload["amount"] = money(rewardAmount);
            auditPayload["envelope_id"] = envelopeId;
            auditPayload["ledger_transaction_id"] = ledgerTransactionId;
            auditPayload["reward_grant_id"] = grantId;
            auditPayload["xp_awarded"] = money(xpAwarded);
            auditPayload["verified_experience"] = verified;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "REWARD_GRANTED",
                                             "reward_grant",
                                             grantId,
                                             auditPayload);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SUBMISSION_REVIEWED",
                                             "submission",
                                             submissionId,
                                             auditPayload);
            Json::Value result = reviewResult(reviewId,
                                              submissionId,
                                              "ACCEPTED",
                                              bountyId,
                                              "ACCEPTED",
                                              grantId,
                                              ledgerTransactionId,
                                              rewardAmount);
            result["xp_awarded"] = money(xpAwarded);
            result["verified_experience"] = money(verified);
            result["reward_class"] = rewardClass;
            return result;
        }

        const std::string bountyStatus =
            decision == "REVISION_REQUESTED" ? "REVISION_REQUESTED"
                                             : "REJECTED";
        auto submissionUpdate = transaction.execSqlSync(
            "UPDATE submissions SET status = $3 "
            "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
            submissionId,
            context.member.organizationId,
            decision);
        if (submissionUpdate.empty())
            throw std::runtime_error("submission status update failed");
        auto bountyUpdate = transaction.execSqlSync(
            "UPDATE bounties SET status = $3 "
            "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
            bountyId,
            context.member.organizationId,
            bountyStatus);
        if (bountyUpdate.empty())
            throw std::runtime_error("bounty status update failed");

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "SUBMISSION_REVIEWED",
                                         "submission",
                                         submissionId,
                                         auditPayload);
        return reviewResult(reviewId,
                            submissionId,
                            decision,
                            bountyId,
                            bountyStatus,
                            "",
                            "",
                            0);
    });
}

Json::Value BountyService::listRewards(const AuthContext& context,
                                       int limit,
                                       int offset)
{
    const bool privileged = hasAnyPrivilegedRole(context);

    std::string sql =
        "SELECT rg.id::text AS id, rg.bounty_id::text AS bounty_id, "
        "b.title AS bounty_title, "
        "rg.submission_id::text AS submission_id, "
        "rg.member_id::text AS member_id, m.username AS member_username, "
        "rg.amount, rg.envelope_id::text AS envelope_id, "
        "e.title AS envelope_title, "
        "rg.ledger_transaction_id::text AS ledger_transaction_id, "
        "rg.approved_by::text AS approved_by, "
        "a.username AS approved_by_username, ";
    sql += web::sqlUtc("rg.created_at");
    sql +=
        " AS created_at "
        "FROM reward_grants rg "
        "JOIN bounties b ON b.id = rg.bounty_id "
        "  AND b.organization_id = rg.organization_id "
        "JOIN members m ON m.id = rg.member_id "
        "  AND m.organization_id = rg.organization_id "
        "JOIN monetary_proposals e ON e.id = rg.envelope_id "
        "  AND e.organization_id = rg.organization_id "
        "JOIN members a ON a.id = rg.approved_by "
        "  AND a.organization_id = rg.organization_id "
        "WHERE rg.organization_id = $1 ";
    if (privileged)
        sql += "ORDER BY rg.created_at DESC LIMIT $2::int OFFSET $3::int";
    else
        sql +=
            "AND rg.member_id = $2 "
            "ORDER BY rg.created_at DESC LIMIT $3::int OFFSET $4::int";

    drogon::orm::Result rows =
        privileged
            ? Database::client()->execSqlSync(
                  sql, context.member.organizationId, limit, offset)
            : Database::client()->execSqlSync(sql,
                                              context.member.organizationId,
                                              context.member.id,
                                              limit,
                                              offset);

    Json::Value items{Json::arrayValue};
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["bounty_id"] = row["bounty_id"].as<std::string>();
        item["bounty_title"] = row["bounty_title"].as<std::string>();
        item["submission_id"] = row["submission_id"].as<std::string>();
        item["member_id"] = row["member_id"].as<std::string>();
        item["member_username"] = row["member_username"].as<std::string>();
        item["amount"] = money(row["amount"].as<std::int64_t>());
        item["envelope_id"] = row["envelope_id"].as<std::string>();
        item["envelope_title"] = row["envelope_title"].as<std::string>();
        item["ledger_transaction_id"] =
            row["ledger_transaction_id"].as<std::string>();
        item["approved_by"] = row["approved_by"].as<std::string>();
        item["approved_by_username"] =
            row["approved_by_username"].as<std::string>();
        item["created_at"] = nullableText(row["created_at"]);
        items.append(item);
    }

    auto totals =
        privileged
            ? Database::client()->execSqlSync(
                  "SELECT COUNT(*) AS total FROM reward_grants rg "
                  "WHERE rg.organization_id = $1",
                  context.member.organizationId)
            : Database::client()->execSqlSync(
                  "SELECT COUNT(*) AS total FROM reward_grants rg "
                  "WHERE rg.organization_id = $1 AND rg.member_id = $2",
                  context.member.organizationId,
                  context.member.id);

    Json::Value result;
    result["items"] = items;
    result["total"] = money(totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

}  // namespace dcms::application
