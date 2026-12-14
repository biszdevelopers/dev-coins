#include "application/bounty/BountyService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Field.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/auth/AuthContext.h"
#include "application/archive/ArchiveService.h"
#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/bounty/TeamAllocation.h"
#include "domain/progression/XpPolicy.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

using drogon::orm::Field;
using drogon::orm::Row;
using infrastructure::Transaction;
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
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return;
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

Json::Value scoresToObject(const Json::Value& raw)
{
    if (raw.isObject())
        return raw;
    if (!raw.isArray())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores must be a JSON object or array");
    Json::Value scores{Json::objectValue};
    for (const auto& entry : raw)
    {
        if (!entry.isObject())
            throw web::ApiError(
                400, "INVALID_FIELD", "each score entry must be an object");
        std::string name;
        if (entry.isMember("name") && entry["name"].isString())
            name = entry["name"].asString();
        else if (entry.isMember("criterion") &&
                 entry["criterion"].isString())
            name = entry["criterion"].asString();
        else
            throw web::ApiError(
                400, "INVALID_FIELD", "each score entry needs a criterion name");
        if (!entry.isMember("score"))
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "each score entry needs a numeric score");
        scores[name] = entry["score"];
    }
    return scores;
}

struct ScoreOutcome
{
    Json::Value scores{Json::objectValue};
    int total{0};
    bool computed{false};
};

ScoreOutcome evaluateScores(const Json::Value& body,
                            const Json::Value& rubric)
{
    ScoreOutcome outcome;
    if (!body.isMember("scores") || body["scores"].isNull())
        return outcome;

    Json::Value scores = scoresToObject(body["scores"]);
    if (scores.size() > 25)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores may contain at most 25 criteria");
    for (const auto& name : scores.getMemberNames())
    {
        if (name == "total_score")
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "total_score is computed and may not be a "
                                "criterion name");
        if (name.size() > 100)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "score criteria names must be at most 100 "
                                "characters");
        const Json::Value& value = scores[name];
        if ((value.type() != Json::intValue &&
             value.type() != Json::uintValue))
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "score values must be integers from 0 to 100");
        const int score = value.asInt();
        if (score < 0 || score > 100)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "score values must be between 0 and 100");
    }
    if (jsonText(scores).size() > 8192)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores must serialise to at most 8 KB");

    outcome.scores = scores;
    if (scores.empty())
        return outcome;
    if (!rubric.isObject() || !rubric.isMember("criteria") ||
        !rubric["criteria"].isArray())
        return outcome;

    std::map<std::string, int> weights;
    int totalWeight = 0;
    for (const auto& criterion : rubric["criteria"])
    {
        if (!criterion.isObject() || !criterion.isMember("name") ||
            !criterion["name"].isString() || !criterion.isMember("weight"))
            continue;
        const int weight = criterion["weight"].isInt()
                               ? criterion["weight"].asInt()
                               : 0;
        if (weight <= 0)
            continue;
        weights[criterion["name"].asString()] += weight;
        totalWeight += weight;
    }
    if (totalWeight <= 0)
        return outcome;

    if (scores.size() != weights.size())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "scores must include every rubric criterion");
    std::int64_t weighted = 0;
    for (const auto& entry : weights)
    {
        if (!scores.isMember(entry.first))
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "scores must include every rubric criterion");
        weighted += static_cast<std::int64_t>(scores[entry.first].asInt()) *
                    entry.second;
    }
    outcome.total =
        static_cast<int>((weighted + totalWeight / 2) / totalWeight);
    outcome.computed = true;
    return outcome;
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
        "b.reward_min, b.reward_max, b.max_team_size, ";
    sql += web::sqlUtc("b.deadline");
    sql += " AS deadline, ";
    sql += web::sqlUtc("b.registration_deadline");
    sql +=
        " AS registration_deadline, b.reviewer_id::text AS reviewer_id, "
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
    item["max_team_size"] = row["max_team_size"].as<int>();
    item["deadline"] = nullableText(row["deadline"]);
    item["registration_deadline"] =
        nullableText(row["registration_deadline"]);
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
    item["milestone_id"] = nullableText(row["milestone_id"]);
    item["member_id"] = row["member_id"].as<std::string>();
    item["member_username"] = row["member_username"].as<std::string>();
    item["content"] = row["content"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = nullableText(row["created_at"]);
    return item;
}

Json::Value milestoneJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["bounty_id"] = row["bounty_id"].as<std::string>();
    item["ordinal"] = row["ordinal"].as<int>();
    item["title"] = row["title"].as<std::string>();
    item["deliverables"] = row["deliverables"].as<std::string>();
    item["acceptance_criteria"] =
        row["acceptance_criteria"].as<std::string>();
    item["deadline"] = nullableText(row["deadline"]);
    item["amount_minor"] = money(row["amount_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["submission_id"] = nullableText(row["submission_id"]);
    item["settled_at"] = nullableText(row["settled_at"]);
    return item;
}

struct TeamContext
{
    std::string bountyId;
    std::string claimedBy;
    int maxTeamSize{1};
    Json::Value registrationDeadline{Json::Value::null};
};

Json::Value teamMemberJson(const Row& row)
{
    Json::Value item;
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["display_name"] = row["display_name"].as<std::string>();
    item["is_leader"] = row["is_leader"].as<bool>();
    item["share_bps"] = row["share_bps"].as<int>();
    item["status"] = row["status"].as<std::string>();
    item["allocation_accepted"] =
        !row["allocation_accepted_at"].isNull();
    item["allocation_accepted_at"] =
        nullableText(row["allocation_accepted_at"]);
    item["requested_at"] = nullableText(row["requested_at"]);
    item["joined_at"] = nullableText(row["joined_at"]);
    return item;
}

Json::Value teamPayload(Transaction& transaction,
                        const AuthContext& context,
                        const TeamContext& team)
{
    auto rows = transaction.execSqlSync(
        "SELECT t.member_id::text AS member_id, m.username, "
        "COALESCE(m.display_name, '') AS display_name, t.is_leader, "
        "t.share_bps, t.status, "
        "t.allocation_accepted_at, t.requested_at, t.joined_at "
        "FROM bounty_team_members t "
        "JOIN members m ON m.id = t.member_id "
        "  AND m.organization_id = t.organization_id "
        "WHERE t.organization_id = $1 AND t.bounty_id = $2 "
        "ORDER BY t.is_leader DESC, t.joined_at NULLS LAST, "
        "         t.requested_at, t.id",
        context.member.organizationId,
        team.bountyId);

    Json::Value members{Json::arrayValue};
    bool viewerJoined = false;
    bool viewerPending = false;
    bool viewerLeader = false;
    bool viewerAccepted = false;
    int viewerShare = 0;
    int activeCount = 0;
    int activeShareTotal = 0;
    bool allocationAccepted = true;

    for (const auto& row : rows)
    {
        members.append(teamMemberJson(row));
        const std::string status = row["status"].as<std::string>();
        if (status == "ACTIVE")
        {
            ++activeCount;
            activeShareTotal += row["share_bps"].as<int>();
            if (row["allocation_accepted_at"].isNull())
                allocationAccepted = false;
        }
        if (row["member_id"].as<std::string>() == context.member.id)
        {
            viewerJoined = status == "ACTIVE";
            viewerPending = status == "PENDING";
            viewerLeader = row["is_leader"].as<bool>() && viewerJoined;
            viewerShare = row["share_bps"].as<int>();
            viewerAccepted = !row["allocation_accepted_at"].isNull();
        }
    }

    const bool synthFallback = rows.empty() && !team.claimedBy.empty();
    if (synthFallback)
    {
        auto claimant = transaction.execSqlSync(
            "SELECT username, COALESCE(display_name, '') AS display_name "
            "FROM members WHERE organization_id = $1 AND id = $2",
            context.member.organizationId,
            team.claimedBy);
        Json::Value item;
        item["member_id"] = team.claimedBy;
        item["username"] =
            claimant.empty() ? "" : claimant[0]["username"].as<std::string>();
        item["display_name"] = claimant.empty()
                                   ? ""
                                   : claimant[0]["display_name"]
                                         .as<std::string>();
        item["is_leader"] = true;
        item["share_bps"] = 10000;
        item["status"] = "ACTIVE";
        item["allocation_accepted"] = true;
        item["allocation_accepted_at"] = Json::Value::null;
        item["requested_at"] = Json::Value::null;
        item["joined_at"] = Json::Value::null;
        members.append(item);
        activeCount = 1;
        activeShareTotal = 10000;
        allocationAccepted = true;
        if (team.claimedBy == context.member.id)
            viewerJoined = viewerLeader = viewerAccepted = true;
        viewerShare = 10000;
    }

    const bool canManage =
        context.member.hasRole("ADMIN") || viewerLeader;
    Json::Value payload;
    payload["bounty_id"] = team.bountyId;
    payload["max_team_size"] = team.maxTeamSize;
    payload["registration_deadline"] = team.registrationDeadline;
    payload["members"] = members;
    payload["active_count"] = activeCount;
    payload["seats_available"] =
        std::max(0, team.maxTeamSize - activeCount);
    payload["total_share_bps"] = activeShareTotal;
    payload["allocation_accepted"] = allocationAccepted;
    payload["can_manage"] = canManage;
    payload["viewer_joined"] = viewerJoined;
    payload["viewer_pending"] = viewerPending;
    payload["viewer_is_leader"] = viewerLeader;
    payload["viewer_share_bps"] = viewerShare;
    payload["viewer_allocation_accepted"] = viewerAccepted;
    return payload;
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
        "s.milestone_id::text AS milestone_id, "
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

    std::string milestoneSql =
        "SELECT id::text AS id, bounty_id::text AS bounty_id, ordinal, "
        "title, deliverables, acceptance_criteria, ";
    milestoneSql += web::sqlUtc("deadline");
    milestoneSql +=
        " AS deadline, amount_minor, status, "
        "submission_id::text AS submission_id, ";
    milestoneSql += web::sqlUtc("settled_at");
    milestoneSql +=
        " AS settled_at FROM bounty_milestones "
        "WHERE organization_id = $1 AND bounty_id = $2 ORDER BY ordinal";
    Json::Value milestones{Json::arrayValue};
    for (const auto& row : transaction.execSqlSync(
             milestoneSql, context.member.organizationId, bountyId))
        milestones.append(milestoneJson(row));

    TeamContext team;
    team.bountyId = bountyId;
    team.claimedBy = rows[0]["claimed_by"].isNull()
                         ? ""
                         : rows[0]["claimed_by"].as<std::string>();
    team.maxTeamSize = rows[0]["max_team_size"].as<int>();
    team.registrationDeadline =
        nullableText(rows[0]["registration_deadline"]);

    Json::Value detail;
    detail["bounty"] = bountyJson(rows[0]);
    detail["submissions"] = items;
    detail["milestones"] = milestones;
    detail["team"] = teamPayload(transaction, context, team);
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

struct BountyState
{
    std::string id;
    std::string status;
    std::string claimedBy;
    std::string reviewerId;
    std::string createdBy;
    std::int64_t rewardMin{0};
    std::int64_t rewardMax{0};
    std::string envelopeId;
    std::string rubric;
    int maxTeamSize{1};
    bool registrationOpen{true};
    Json::Value registrationDeadline{Json::Value::null};
};

BountyState loadBountyState(Transaction& transaction,
                            const std::string& organizationId,
                            const std::string& bountyId,
                            bool forUpdate)
{
    std::string sql =
        "SELECT id::text AS id, status, claimed_by::text AS claimed_by, "
        "reviewer_id::text AS reviewer_id, created_by::text AS created_by, "
        "reward_min, reward_max, envelope_id::text AS envelope_id, "
        "rubric::text AS rubric, max_team_size, ";
    sql += web::sqlUtc("registration_deadline");
    sql +=
        " AS registration_deadline, "
        "(registration_deadline IS NULL OR registration_deadline > now()) "
        "AS registration_open "
        "FROM bounties WHERE organization_id = $1 AND id = $2";
    if (forUpdate)
        sql += " FOR UPDATE";
    auto rows =
        transaction.execSqlSync(sql, organizationId, bountyId);
    if (rows.empty())
        throw web::ApiError(404, "BOUNTY_NOT_FOUND", "Bounty not found");

    BountyState state;
    state.id = rows[0]["id"].as<std::string>();
    state.status = rows[0]["status"].as<std::string>();
    state.claimedBy = rows[0]["claimed_by"].isNull()
                          ? ""
                          : rows[0]["claimed_by"].as<std::string>();
    state.reviewerId = rows[0]["reviewer_id"].isNull()
                           ? ""
                           : rows[0]["reviewer_id"].as<std::string>();
    state.createdBy = rows[0]["created_by"].as<std::string>();
    state.rewardMin = rows[0]["reward_min"].as<std::int64_t>();
    state.rewardMax = rows[0]["reward_max"].as<std::int64_t>();
    state.envelopeId = rows[0]["envelope_id"].isNull()
                           ? ""
                           : rows[0]["envelope_id"].as<std::string>();
    state.rubric = rows[0]["rubric"].as<std::string>();
    state.maxTeamSize = rows[0]["max_team_size"].as<int>();
    state.registrationOpen = rows[0]["registration_open"].as<bool>();
    state.registrationDeadline = nullableText(rows[0]["registration_deadline"]);
    return state;
}

bool callerIsTeamLeader(Transaction& transaction,
                        const AuthContext& context,
                        const std::string& bountyId)
{
    if (context.member.hasRole("ADMIN"))
        return true;
    auto rows = transaction.execSqlSync(
        "SELECT 1 FROM bounty_team_members "
        "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
        "AND status = 'ACTIVE' AND is_leader",
        context.member.organizationId,
        bountyId,
        context.member.id);
    return !rows.empty();
}

struct TeamRecipient
{
    std::string memberId;
    int shareBps{0};
};

std::vector<TeamRecipient> teamRecipients(Transaction& transaction,
                                          const BountyState& bounty,
                                          const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT member_id::text AS member_id, share_bps, "
        "allocation_accepted_at "
        "FROM bounty_team_members "
        "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' "
        "ORDER BY joined_at NULLS LAST, requested_at, id FOR UPDATE",
        organizationId,
        bounty.id);

    if (rows.empty())
    {
        if (bounty.claimedBy.empty())
            throw web::ApiError(409,
                                "NO_TEAM",
                                "The bounty has no claimant or active team");
        TeamRecipient fallback;
        fallback.memberId = bounty.claimedBy;
        fallback.shareBps = 10000;
        return {fallback};
    }

    std::vector<TeamRecipient> recipients;
    int total = 0;
    for (const auto& row : rows)
    {
        if (row["allocation_accepted_at"].isNull())
            throw web::ApiError(
                409,
                "ALLOCATION_NOT_ACCEPTED",
                "Every active team member must accept the reward allocation "
                "before payment");
        TeamRecipient recipient;
        recipient.memberId = row["member_id"].as<std::string>();
        recipient.shareBps = row["share_bps"].as<int>();
        total += recipient.shareBps;
        recipients.push_back(recipient);
    }
    if (total != domain::kTotalShareBps)
        throw web::ApiError(409,
                            "INVALID_ALLOCATION",
                            "Active team shares must total 10000 basis points");
    return recipients;
}

struct GrantResult
{
    std::string grantId;
    std::string memberId;
    std::int64_t amount{0};
    std::int64_t xp{0};
    int verified{0};
    std::string rewardClass;
};

struct TeamPayout
{
    std::vector<GrantResult> grants;
    std::string ledgerTransactionId;
    std::int64_t paid{0};
};

TeamPayout payTeam(Transaction& transaction,
                   const AuthContext& context,
                   const BountyState& bounty,
                   const std::string& submissionId,
                   std::int64_t totalAmount)
{
    const std::vector<TeamRecipient> recipients =
        teamRecipients(transaction, bounty, context.member.organizationId);
    if (bounty.envelopeId.empty())
        throw web::ApiError(409,
                            "NO_ENVELOPE",
                            "The bounty has no reward envelope");

    std::vector<std::pair<std::string, std::int64_t>> shares;
    std::int64_t payable = 0;
    for (const auto& recipient : recipients)
    {
        const std::int64_t amount = domain::shareAmountMinor(
            totalAmount, recipient.shareBps);
        if (amount <= 0)
            continue;
        auto duplicate = transaction.execSqlSync(
            "SELECT 1 FROM reward_grants "
            "WHERE organization_id = $1 AND submission_id = $2 "
            "AND member_id = $3",
            context.member.organizationId,
            submissionId,
            recipient.memberId);
        if (!duplicate.empty())
            throw web::ApiError(
                409,
                "DUPLICATE_REWARD",
                "This submission has already been paid to this member");
        shares.emplace_back(recipient.memberId, amount);
        payable += amount;
    }
    if (shares.empty())
        throw web::ApiError(422,
                            "REWARD_TOO_SMALL",
                            "The reward is too small to split across the "
                            "active team");

    const EnvelopeState envelope = lockApprovedEnvelope(
        transaction,
        context.member.organizationId,
        bounty.envelopeId,
        true);
    if (envelope.amount - envelope.consumed < payable)
        throw web::ApiError(409,
                            "INSUFFICIENT_ENVELOPE",
                            "The reward envelope has insufficient remaining "
                            "balance");

    const std::string issuanceWallet =
        systemWalletId(transaction,
                       context.member.organizationId,
                       "ISSUANCE_CONTROL");

    LedgerTransactionSpec spec;
    spec.organizationId = context.member.organizationId;
    spec.kind = "ISSUANCE";
    spec.description = "Bounty reward grant";
    spec.referenceType = "REWARD_GRANT";
    spec.referenceId = submissionId;
    spec.createdBy = context.member.id;
    spec.postings.push_back({issuanceWallet, -payable});
    for (const auto& share : shares)
        spec.postings.push_back(
            {memberWalletId(transaction,
                            context.member.organizationId,
                            share.first),
             share.second});
    const std::string ledgerTransactionId =
        postLedgerTransaction(transaction, spec);

    auto envelopeUpdate = transaction.execSqlSync(
        "UPDATE monetary_proposals "
        "SET envelope_consumed = envelope_consumed + $3 "
        "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
        envelope.id,
        context.member.organizationId,
        payable);
    if (envelopeUpdate.empty())
        throw std::runtime_error("envelope update failed");

    TeamPayout payout;
    payout.ledgerTransactionId = ledgerTransactionId;
    payout.paid = payable;

    for (const auto& share : shares)
    {
        const std::string& memberId = share.first;
        const std::int64_t amount = share.second;
        auto grant = transaction.execSqlSync(
            "INSERT INTO reward_grants "
            "(organization_id, bounty_id, submission_id, member_id, "
            " amount, envelope_id, ledger_transaction_id, approved_by) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) "
            "RETURNING id::text",
            context.member.organizationId,
            bounty.id,
            submissionId,
            memberId,
            amount,
            envelope.id,
            ledgerTransactionId,
            context.member.id);
        if (grant.empty())
            throw std::runtime_error("reward grant insert failed");
        const std::string grantId = grant[0]["id"].as<std::string>();

        GrantResult result;
        result.grantId = grantId;
        result.memberId = memberId;
        result.amount = amount;

        const auto automaticXp = domain::contributionXp(amount);
        if (automaticXp.has_value() && *automaticXp > 0)
        {
            result.xp = *automaticXp;
            XpService::appendEvent(transaction,
                                   context.member.organizationId,
                                   memberId,
                                   result.xp,
                                   0,
                                   "BOUNTY_REWARD",
                                   "Contribution award: 3 XP per DC",
                                   "REWARD_GRANT",
                                   grantId,
                                   context.member.id);
        }

        result.rewardClass = rewardClassForMinor(amount);
        result.verified =
            domain::verifiedExperienceForClass(result.rewardClass);
        if (result.verified > 0)
        {
            transaction.execSqlSync(
                "INSERT INTO verified_experience_events "
                "(organization_id, member_id, delta, source, "
                " reference_type, reference_id, description) "
                "VALUES ($1, $2, $3, $4, 'REWARD_GRANT', $5, $6)",
                context.member.organizationId,
                memberId,
                static_cast<std::int64_t>(result.verified),
                "BOUNTY_" + result.rewardClass,
                grantId,
                "Accepted " + result.rewardClass + " contribution");
            auto verifiedTotal = transaction.execSqlSync(
                "SELECT total FROM verified_experience "
                "WHERE organization_id = $1 AND member_id = $2",
                context.member.organizationId,
                memberId);
            const auto total = verifiedTotal.empty()
                                   ? 0
                                   : verifiedTotal[0]["total"]
                                         .as<std::int64_t>();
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
            "You received " + std::to_string(amount / 100) + " DC and " +
                std::to_string(result.xp) + " earned XP.",
            "reward_grant",
            grantId);

        Json::Value auditPayload;
        auditPayload["submission_id"] = submissionId;
        auditPayload["bounty_id"] = bounty.id;
        auditPayload["amount"] = money(amount);
        auditPayload["envelope_id"] = envelope.id;
        auditPayload["ledger_transaction_id"] = ledgerTransactionId;
        auditPayload["reward_grant_id"] = grantId;
        auditPayload["member_id"] = memberId;
        auditPayload["xp_awarded"] = money(result.xp);
        auditPayload["verified_experience"] = result.verified;
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "REWARD_GRANTED",
                                         "reward_grant",
                                         grantId,
                                         auditPayload);
        payout.grants.push_back(result);
    }
    return payout;
}

void rebalanceTeam(Transaction& transaction,
                   const std::string& organizationId,
                   const std::string& bountyId,
                   bool keepExistingAcceptance)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text AS id, is_leader, share_bps "
        "FROM bounty_team_members "
        "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' "
        "ORDER BY joined_at NULLS LAST, requested_at, id FOR UPDATE",
        organizationId,
        bountyId);
    const std::vector<int> shares =
        domain::equalSharesBps(static_cast<int>(rows.size()));
    for (std::size_t index = 0; index < rows.size(); ++index)
    {
        const int newShare = shares[index];
        const bool keepAccepted =
            keepExistingAcceptance && rows[index]["is_leader"].as<bool>();
        if (keepAccepted)
        {
            transaction.execSqlSync(
                "UPDATE bounty_team_members SET share_bps = $2 WHERE id = $1",
                rows[index]["id"].as<std::string>(),
                newShare);
            continue;
        }
        transaction.execSqlSync(
            "UPDATE bounty_team_members "
            "SET share_bps = $2, "
            "    allocation_accepted_at = CASE WHEN share_bps <> $2 "
            "        THEN NULL ELSE allocation_accepted_at END "
            "WHERE id = $1",
            rows[index]["id"].as<std::string>(),
            newShare);
    }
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

struct MilestoneInput
{
    int ordinal{0};
    std::string title;
    std::string deliverables;
    std::string acceptanceCriteria;
    std::string deadline;
    std::int64_t amountMinor{0};
};

std::vector<MilestoneInput> parseMilestones(const Json::Value& body,
                                            std::int64_t rewardMax)
{
    std::vector<MilestoneInput> milestones;
    if (!body.isMember("milestones") || body["milestones"].isNull())
        return milestones;
    const Json::Value& items = body["milestones"];
    if (!items.isArray())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "milestones must be an array");
    if (items.empty() || items.size() > 20)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "milestones must contain between 1 and 20 items");

    std::set<int> ordinals;
    std::int64_t total = 0;
    for (const auto& item : items)
    {
        if (!item.isObject())
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "each milestone must be an object");
        MilestoneInput milestone;
        const std::int64_t ordinal =
            web::requireInt64(item, "ordinal", 1);
        if (ordinal > 20)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone ordinal must be between 1 and 20");
        if (!ordinals.insert(static_cast<int>(ordinal)).second)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone ordinals must be unique");
        milestone.ordinal = static_cast<int>(ordinal);
        milestone.title = web::requireString(item, "title", 200);
        milestone.deliverables = web::optionalString(item, "deliverables");
        if (milestone.deliverables.size() > 20000)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone deliverables are too long");
        milestone.acceptanceCriteria =
            web::optionalString(item, "acceptance_criteria");
        if (milestone.acceptanceCriteria.size() > 20000)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone acceptance_criteria is too long");
        milestone.deadline = web::optionalString(item, "deadline");
        validateDeadlineFormat(milestone.deadline);
        milestone.amountMinor =
            web::requireInt64(item, "amount_minor", 1);
        if (milestone.amountMinor > 1000000000000000LL)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone amount_minor exceeds the maximum "
                                "supported value");
        if (total + milestone.amountMinor < total)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "milestone amounts overflow");
        total += milestone.amountMinor;
        milestones.push_back(milestone);
    }
    if (total > rewardMax)
        throw web::ApiError(422,
                            "MILESTONE_TOTAL_EXCEEDS_REWARD",
                            "Milestone amounts may not exceed reward_max");
    return milestones;
}

}  // namespace

Json::Value BountyService::listBounties(const AuthContext& context,
                                        const std::string& status,
                                        int limit,
                                        int offset)
{
    validateStatusFilter(status);

    auto rows = Database::client().execSqlSync(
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

    auto totals = Database::client().execSqlSync(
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
    const std::int64_t maxTeamSize =
        web::optionalInt64(body, "max_team_size", 1);
    if (maxTeamSize < 1 || maxTeamSize > 8)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "max_team_size must be between 1 and 8");
    const std::string deadline = web::optionalString(body, "deadline");
    validateDeadlineFormat(deadline);
    const std::string registrationDeadline =
        web::optionalString(body, "registration_deadline");
    validateDeadlineFormat(registrationDeadline);
    const std::string envelopeId =
        web::optionalString(body, "envelope_id");
    if (!envelopeId.empty())
        requireUuid(envelopeId, "envelope_id");
    const Json::Value rubric = validateRubric(body);
    const std::vector<MilestoneInput> milestones =
        parseMilestones(body, rewardMax);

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
        if (!registrationDeadline.empty())
        {
            auto registrationCheck = transaction.execSqlSync(
                "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future",
                registrationDeadline);
            if (registrationCheck.empty() ||
                !registrationCheck[0]["is_future"].as<bool>())
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "registration_deadline must be in the "
                                    "future");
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
            " created_by, max_team_size, registration_deadline) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9::bigint, $10::bigint, "
            "        NULLIF($11, '')::timestamptz, NULLIF($12, '')::uuid, "
            "        NULLIF($13, '')::uuid, 'OPEN', $14::jsonb, $15, $16, "
            "        NULLIF($17, '')::timestamptz) "
            "RETURNING id::text",
            context.member.organizationId,
            title,
            description,
            objective,
            deliverables,
            acceptanceCriteria,
            category,
            difficulty,
            std::to_string(rewardMin),
            std::to_string(rewardMax),
            deadline,
            reviewerId,
            envelopeId,
            jsonText(rubric),
            context.member.id,
            static_cast<int>(maxTeamSize),
            registrationDeadline);
        if (inserted.empty())
            throw std::runtime_error("bounty insert failed");
        const std::string bountyId =
            inserted[0]["id"].as<std::string>();

        for (const auto& milestone : milestones)
        {
            transaction.execSqlSync(
                "INSERT INTO bounty_milestones "
                "(organization_id, bounty_id, ordinal, title, deliverables, "
                " acceptance_criteria, deadline, amount_minor) "
                "VALUES ($1, $2, $3, $4, $5, $6, "
                "        NULLIF($7, '')::timestamptz, $8)",
                context.member.organizationId,
                bountyId,
                milestone.ordinal,
                milestone.title,
                milestone.deliverables,
                milestone.acceptanceCriteria,
                milestone.deadline,
                milestone.amountMinor);
        }

        Json::Value payload;
        payload["reward_min"] = money(rewardMin);
        payload["reward_max"] = money(rewardMax);
        payload["category"] = category;
        payload["difficulty"] = difficulty;
        payload["max_team_size"] = money(maxTeamSize);
        payload["milestone_count"] =
            money(static_cast<std::int64_t>(milestones.size()));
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

        transaction.execSqlSync(
            "INSERT INTO bounty_team_members "
            "(organization_id, bounty_id, member_id, is_leader, share_bps, "
            " status, allocation_accepted_at, joined_at) "
            "VALUES ($1, $2, $3, true, 10000, 'ACTIVE', now(), now()) "
            "ON CONFLICT (bounty_id, member_id) DO NOTHING",
            context.member.organizationId,
            bountyId,
            context.member.id);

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

Json::Value BountyService::bountyTeam(const AuthContext& context,
                                      const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, false);
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::joinBountyTeam(const AuthContext& context,
                                          const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        if (bounty.claimedBy.empty() ||
            (bounty.status != "CLAIMED" &&
             bounty.status != "REVISION_REQUESTED"))
            throw web::ApiError(409,
                                "TEAM_NOT_OPEN",
                                "The bounty is not accepting team members");
        if (!bounty.registrationOpen)
            throw web::ApiError(409,
                                "REGISTRATION_CLOSED",
                                "The registration deadline has passed");
        if (bounty.claimedBy == context.member.id)
            throw web::ApiError(409,
                                "ALREADY_ON_TEAM",
                                "The claimant already leads this team");

        // Repair legacy claims created before team rows existed.
        transaction.execSqlSync(
            "INSERT INTO bounty_team_members "
            "(organization_id, bounty_id, member_id, is_leader, share_bps, "
            " status, allocation_accepted_at, joined_at) "
            "VALUES ($1, $2, $3, true, 10000, 'ACTIVE', now(), now()) "
            "ON CONFLICT (bounty_id, member_id) DO NOTHING",
            context.member.organizationId,
            bountyId,
            bounty.claimedBy);

        auto existing = transaction.execSqlSync(
            "SELECT id::text AS id, status FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
            "FOR UPDATE",
            context.member.organizationId,
            bountyId,
            context.member.id);
        if (!existing.empty())
        {
            const std::string status =
                existing[0]["status"].as<std::string>();
            if (status == "ACTIVE")
                throw web::ApiError(409,
                                    "ALREADY_ON_TEAM",
                                    "The member is already on this team");
            if (status == "PENDING")
            {
                TeamContext team;
                team.bountyId = bounty.id;
                team.claimedBy = bounty.claimedBy;
                team.maxTeamSize = bounty.maxTeamSize;
                team.registrationDeadline = bounty.registrationDeadline;
                return teamPayload(transaction, context, team);
            }
        }

        auto active = transaction.execSqlSync(
            "SELECT COUNT(*) AS active_count FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE'",
            context.member.organizationId,
            bountyId);
        const int activeCount =
            active.empty() ? 0 : active[0]["active_count"].as<int>();
        if (activeCount >= bounty.maxTeamSize)
            throw web::ApiError(409,
                                "TEAM_FULL",
                                "The team has no available seats");

        if (existing.empty())
        {
            transaction.execSqlSync(
                "INSERT INTO bounty_team_members "
                "(organization_id, bounty_id, member_id, status) "
                "VALUES ($1, $2, $3, 'PENDING')",
                context.member.organizationId,
                bountyId,
                context.member.id);
        }
        else
        {
            transaction.execSqlSync(
                "UPDATE bounty_team_members "
                "SET status = 'PENDING', is_leader = false, share_bps = 0, "
                "    allocation_accepted_at = NULL, requested_at = now(), "
                "    joined_at = NULL, left_at = NULL "
                "WHERE id = $1",
                existing[0]["id"].as<std::string>());
        }

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_TEAM_JOINED",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::approveTeamMember(const AuthContext& context,
                                             const std::string& bountyId,
                                             const std::string& memberId)
{
    requireUuid(bountyId, "bounty id");
    requireUuid(memberId, "member id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        if (!callerIsTeamLeader(transaction, context, bountyId))
            throw web::ApiError(403,
                                "FORBIDDEN",
                                "Only the team leader or an administrator may "
                                "approve members");
        if (bounty.status != "CLAIMED" &&
            bounty.status != "REVISION_REQUESTED")
            throw web::ApiError(409,
                                "TEAM_NOT_OPEN",
                                "The bounty is not accepting team members");

        auto target = transaction.execSqlSync(
            "SELECT id::text AS id, status FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
            "FOR UPDATE",
            context.member.organizationId,
            bountyId,
            memberId);
        if (target.empty())
            throw web::ApiError(404,
                                "TEAM_MEMBER_NOT_FOUND",
                                "Team member not found");
        if (target[0]["status"].as<std::string>() != "PENDING")
            throw web::ApiError(409,
                                "TEAM_MEMBER_NOT_PENDING",
                                "Only a pending request can be approved");

        auto active = transaction.execSqlSync(
            "SELECT COUNT(*) AS active_count FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE'",
            context.member.organizationId,
            bountyId);
        const int priorActive =
            active.empty() ? 0 : active[0]["active_count"].as<int>();
        if (priorActive >= bounty.maxTeamSize)
            throw web::ApiError(409,
                                "TEAM_FULL",
                                "The team has no available seats");

        transaction.execSqlSync(
            "UPDATE bounty_team_members "
            "SET status = 'ACTIVE', joined_at = now(), left_at = NULL, "
            "    is_leader = false "
            "WHERE id = $1",
            target[0]["id"].as<std::string>());
        rebalanceTeam(transaction,
                      context.member.organizationId,
                      bountyId,
                      priorActive == 1);
        transaction.execSqlSync(
            "UPDATE bounty_team_members SET allocation_accepted_at = now() "
            "WHERE id = $1",
            target[0]["id"].as<std::string>());

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_TEAM_APPROVED",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::rejectTeamMember(const AuthContext& context,
                                            const std::string& bountyId,
                                            const std::string& memberId)
{
    requireUuid(bountyId, "bounty id");
    requireUuid(memberId, "member id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        if (!callerIsTeamLeader(transaction, context, bountyId))
            throw web::ApiError(403,
                                "FORBIDDEN",
                                "Only the team leader or an administrator may "
                                "reject members");

        auto target = transaction.execSqlSync(
            "SELECT id::text AS id, status FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
            "FOR UPDATE",
            context.member.organizationId,
            bountyId,
            memberId);
        if (target.empty())
            throw web::ApiError(404,
                                "TEAM_MEMBER_NOT_FOUND",
                                "Team member not found");
        if (target[0]["status"].as<std::string>() != "PENDING")
            throw web::ApiError(409,
                                "TEAM_MEMBER_NOT_PENDING",
                                "Only a pending request can be rejected");

        transaction.execSqlSync(
            "UPDATE bounty_team_members "
            "SET status = 'LEFT', left_at = now(), is_leader = false, "
            "    share_bps = 0, allocation_accepted_at = NULL "
            "WHERE id = $1",
            target[0]["id"].as<std::string>());

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_TEAM_REJECTED",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::setTeamShares(const AuthContext& context,
                                         const std::string& bountyId,
                                         const Json::Value& body)
{
    requireUuid(bountyId, "bounty id");
    if (!body.isMember("shares") || !body["shares"].isArray())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "shares must be an array");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        if (!callerIsTeamLeader(transaction, context, bountyId))
            throw web::ApiError(403,
                                "FORBIDDEN",
                                "Only the team leader or an administrator may "
                                "set shares");

        auto rows = transaction.execSqlSync(
            "SELECT member_id::text AS member_id, id::text AS id, share_bps "
            "FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' "
            "FOR UPDATE",
            context.member.organizationId,
            bountyId);
        std::map<std::string, std::string> activeRowIds;
        for (const auto& row : rows)
            activeRowIds[row["member_id"].as<std::string>()] =
                row["id"].as<std::string>();

        std::map<std::string, int> requested;
        int total = 0;
        for (const auto& item : body["shares"])
        {
            if (!item.isObject())
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "each share must be an object");
            const std::string memberId =
                web::requireString(item, "member_id", 36);
            requireUuid(memberId, "member_id");
            const std::int64_t share =
                web::requireInt64(item, "share_bps", 0);
            if (share > 10000)
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "share_bps must be between 0 and 10000");
            if (activeRowIds.find(memberId) == activeRowIds.end())
                throw web::ApiError(
                    422,
                    "TEAM_MEMBER_NOT_ACTIVE",
                    "shares may only reference active team members");
            if (requested.find(memberId) != requested.end())
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "each team member may appear only once");
            requested[memberId] = static_cast<int>(share);
            total += static_cast<int>(share);
        }
        if (requested.size() != activeRowIds.size() ||
            total != domain::kTotalShareBps)
            throw web::ApiError(
                422,
                "INVALID_ALLOCATION",
                "shares must cover every active member and total 10000 basis "
                "points");

        for (const auto& entry : requested)
        {
            transaction.execSqlSync(
                "UPDATE bounty_team_members "
                "SET share_bps = $2, "
                "    allocation_accepted_at = CASE WHEN share_bps <> $2 "
                "        THEN NULL ELSE allocation_accepted_at END "
                "WHERE id = $1",
                activeRowIds[entry.first],
                entry.second);
        }

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_TEAM_SHARES_SET",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::consentTeamAllocation(const AuthContext& context,
                                                 const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        auto updated = transaction.execSqlSync(
            "UPDATE bounty_team_members SET allocation_accepted_at = now() "
            "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
            "AND status = 'ACTIVE' RETURNING id::text",
            context.member.organizationId,
            bountyId,
            context.member.id);
        if (updated.empty())
            throw web::ApiError(409,
                                "NOT_TEAM_MEMBER",
                                "Only an active team member may accept the "
                                "allocation");
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::leaveBountyTeam(const AuthContext& context,
                                           const std::string& bountyId)
{
    requireUuid(bountyId, "bounty id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        auto own = transaction.execSqlSync(
            "SELECT id::text AS id, is_leader FROM bounty_team_members "
            "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 "
            "AND status = 'ACTIVE' FOR UPDATE",
            context.member.organizationId,
            bountyId,
            context.member.id);
        if (own.empty())
            throw web::ApiError(409,
                                "NOT_TEAM_MEMBER",
                                "Only an active team member may leave");
        const std::string rowId = own[0]["id"].as<std::string>();
        const bool leader = own[0]["is_leader"].as<bool>();

        if (leader)
        {
            auto submissions = transaction.execSqlSync(
                "SELECT 1 FROM submissions "
                "WHERE organization_id = $1 AND bounty_id = $2 LIMIT 1",
                context.member.organizationId,
                bountyId);
            if (!submissions.empty())
                throw web::ApiError(409,
                                    "LEADER_CANNOT_LEAVE",
                                    "The team leader cannot leave after work "
                                    "has been submitted");

            auto successor = transaction.execSqlSync(
                "SELECT id::text AS id FROM bounty_team_members "
                "WHERE organization_id = $1 AND bounty_id = $2 "
                "AND status = 'ACTIVE' AND id <> $3 "
                "ORDER BY joined_at NULLS LAST, requested_at, id "
                "FOR UPDATE",
                context.member.organizationId,
                bountyId,
                rowId);
            if (successor.empty())
                throw web::ApiError(409,
                                    "LEADER_REQUIRED",
                                    "The team leader cannot leave without an "
                                    "active successor");
            transaction.execSqlSync(
                "UPDATE bounty_team_members SET is_leader = false "
                "WHERE id = $1",
                rowId);
            transaction.execSqlSync(
                "UPDATE bounty_team_members SET is_leader = true "
                "WHERE id = $1",
                successor[0]["id"].as<std::string>());
        }

        transaction.execSqlSync(
            "UPDATE bounty_team_members "
            "SET status = 'LEFT', left_at = now(), is_leader = false, "
            "    share_bps = 0, allocation_accepted_at = NULL "
            "WHERE id = $1",
            rowId);
        rebalanceTeam(transaction,
                      context.member.organizationId,
                      bountyId,
                      false);

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "BOUNTY_TEAM_LEFT",
                                         "bounty",
                                         bountyId,
                                         Json::Value(Json::objectValue));
        TeamContext team;
        team.bountyId = bounty.id;
        team.claimedBy = bounty.claimedBy;
        team.maxTeamSize = bounty.maxTeamSize;
        team.registrationDeadline = bounty.registrationDeadline;
        return teamPayload(transaction, context, team);
    });
}

Json::Value BountyService::createSubmission(const AuthContext& context,
                                            const std::string& bountyId,
                                            const Json::Value& body)
{
    requireUuid(bountyId, "bounty id");
    const std::string content =
        web::requireString(body, "content", 20000);
    const std::string milestoneId =
        web::optionalString(body, "milestone_id");
    if (!milestoneId.empty())
        requireUuid(milestoneId, "milestone_id");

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
        bool allowed = claimant == context.member.id;
        if (!allowed)
        {
            auto member = transaction.execSqlSync(
                "SELECT 1 FROM bounty_team_members "
                "WHERE organization_id = $1 AND bounty_id = $2 "
                "AND member_id = $3 AND status = 'ACTIVE'",
                context.member.organizationId,
                bountyId,
                context.member.id);
            allowed = !member.empty();
        }
        if (!allowed)
            throw web::ApiError(403,
                                "NOT_BOUNTY_TEAM_MEMBER",
                                "Only the claimant or an active team member "
                                "may submit work");

        if (!milestoneId.empty())
        {
            auto milestone = transaction.execSqlSync(
                "SELECT id::text AS id, status FROM bounty_milestones "
                "WHERE organization_id = $1 AND bounty_id = $2 AND id = $3 "
                "FOR UPDATE",
                context.member.organizationId,
                bountyId,
                milestoneId);
            if (milestone.empty())
                throw web::ApiError(
                    404, "MILESTONE_NOT_FOUND", "Milestone not found");
            const std::string milestoneStatus =
                milestone[0]["status"].as<std::string>();
            if (milestoneStatus != "PENDING" &&
                milestoneStatus != "SUBMITTED")
                throw web::ApiError(
                    409,
                    "MILESTONE_NOT_SUBMITTABLE",
                    "The milestone is not accepting submissions");
        }

        auto submission = transaction.execSqlSync(
            "INSERT INTO submissions "
            "(organization_id, bounty_id, member_id, content, status, "
            " milestone_id) "
            "VALUES ($1, $2, $3, $4, 'SUBMITTED', "
            "        NULLIF($5, '')::uuid) RETURNING id::text",
            context.member.organizationId,
            bountyId,
            context.member.id,
            content,
            milestoneId);
        if (submission.empty())
            throw std::runtime_error("submission insert failed");
        const std::string submissionId =
            submission[0]["id"].as<std::string>();

        if (!milestoneId.empty())
        {
            auto milestoneUpdate = transaction.execSqlSync(
                "UPDATE bounty_milestones "
                "SET status = 'SUBMITTED', submission_id = $3 "
                "WHERE organization_id = $1 AND id = $2 RETURNING id::text",
                context.member.organizationId,
                milestoneId,
                submissionId);
            if (milestoneUpdate.empty())
                throw std::runtime_error("milestone update failed");
        }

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
        if (!milestoneId.empty())
            payload["milestone_id"] = milestoneId;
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
    const std::string decision =
        web::requireString(body, "decision", 40);
    if (kDecisions.find(decision) == kDecisions.end())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "decision is not allowed");
    const std::string comments =
        web::optionalString(body, "comments");
    if (decision == "ACCEPTED")
        web::requireVerifiedMfa(context);

    return infrastructure::inTransaction([&](Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, "
            "s.member_id::text AS member_id, "
            "s.milestone_id::text AS milestone_id, "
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
        const std::string milestoneId =
            rows[0]["milestone_id"].isNull()
                ? ""
                : rows[0]["milestone_id"].as<std::string>();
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

        const BountyState bounty = loadBountyState(
            transaction, context.member.organizationId, bountyId, true);
        if (bounty.status == "ACCEPTED" || bounty.status == "REJECTED" ||
            bounty.status == "CANCELLED")
            throw web::ApiError(409,
                                "BOUNTY_NOT_REVIEWABLE",
                                "The bounty is already finalized");

        const ScoreOutcome scoreOutcome =
            evaluateScores(body, parseJsonObject(bounty.rubric));
        std::int64_t totalScore = scoreOutcome.total;
        if (!scoreOutcome.computed)
            totalScore = web::requireInt64(body, "total_score", 0);
        if (totalScore > 100)
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "total_score must be between 0 and 100");

        Json::Value storedScores = scoreOutcome.scores;
        storedScores["total_score"] =
            static_cast<Json::Int64>(totalScore);

        auto review = transaction.execSqlSync(
            "INSERT INTO reviews "
            "(organization_id, submission_id, reviewer_id, scores, "
            " total_score, decision, comments) "
            "VALUES ($1, $2, $3, $4::jsonb, $5, $6, $7) RETURNING id::text",
            context.member.organizationId,
            submissionId,
            context.member.id,
            jsonText(storedScores),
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
        if (!milestoneId.empty())
            auditPayload["milestone_id"] = milestoneId;

        if (decision == "ACCEPTED")
        {
            std::int64_t rewardAmount = 0;
            std::string milestoneStatus;
            std::string nextBountyStatus;

            if (!milestoneId.empty())
            {
                auto milestone = transaction.execSqlSync(
                    "SELECT id::text AS id, amount_minor, status "
                    "FROM bounty_milestones "
                    "WHERE organization_id = $1 AND bounty_id = $2 AND id = $3 "
                    "FOR UPDATE",
                    context.member.organizationId,
                    bountyId,
                    milestoneId);
                if (milestone.empty())
                    throw web::ApiError(
                        404, "MILESTONE_NOT_FOUND", "Milestone not found");
                const std::string status =
                    milestone[0]["status"].as<std::string>();
                if (status != "PENDING" && status != "SUBMITTED")
                    throw web::ApiError(409,
                                        "MILESTONE_NOT_REVIEWABLE",
                                        "The milestone is already settled");
                rewardAmount =
                    milestone[0]["amount_minor"].as<std::int64_t>();
                milestoneStatus = "ACCEPTED";
                nextBountyStatus = "CLAIMED";
            }
            else
            {
                rewardAmount = web::requireInt64(body, "reward_amount", 1);
                if (rewardAmount < bounty.rewardMin ||
                    rewardAmount > bounty.rewardMax)
                    throw web::ApiError(422,
                                        "REWARD_OUT_OF_RANGE",
                                        "reward_amount must be within the bounty "
                                        "reward range");
                auto settled = transaction.execSqlSync(
                    "SELECT COALESCE(SUM(amount_minor), 0) AS settled "
                    "FROM bounty_milestones "
                    "WHERE organization_id = $1 AND bounty_id = $2 "
                    "AND status = 'ACCEPTED'",
                    context.member.organizationId,
                    bountyId);
                const std::int64_t milestoneTotal =
                    settled.empty() ? 0
                                    : settled[0]["settled"].as<std::int64_t>();
                if (milestoneTotal + rewardAmount > bounty.rewardMax)
                    throw web::ApiError(
                        422,
                        "REWARD_EXCEEDS_MAX",
                        "Milestone payments plus the final reward exceed "
                        "reward_max");
                nextBountyStatus = "ACCEPTED";
            }

            const TeamPayout payout = payTeam(
                transaction, context, bounty, submissionId, rewardAmount);

            auto submissionUpdate = transaction.execSqlSync(
                "UPDATE submissions SET status = 'ACCEPTED' "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                submissionId,
                context.member.organizationId);
            if (submissionUpdate.empty())
                throw std::runtime_error("submission acceptance failed");
            auto bountyUpdate = transaction.execSqlSync(
                "UPDATE bounties SET status = $3 "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                bountyId,
                context.member.organizationId,
                nextBountyStatus);
            if (bountyUpdate.empty())
                throw std::runtime_error("bounty acceptance failed");
            if (!milestoneId.empty())
            {
                auto milestoneUpdate = transaction.execSqlSync(
                    "UPDATE bounty_milestones "
                    "SET status = 'ACCEPTED', settled_at = now() "
                    "WHERE organization_id = $1 AND id = $2 "
                    "AND status IN ('PENDING', 'SUBMITTED') "
                    "RETURNING id::text",
                    context.member.organizationId,
                    milestoneId);
                if (milestoneUpdate.empty())
                    throw std::runtime_error("milestone settlement failed");
            }

            auditPayload["amount"] = money(payout.paid);
            auditPayload["reward_amount"] = money(rewardAmount);
            auditPayload["envelope_id"] = bounty.envelopeId;
            auditPayload["ledger_transaction_id"] =
                payout.ledgerTransactionId;
            auditPayload["grant_count"] = money(
                static_cast<std::int64_t>(payout.grants.size()));
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SUBMISSION_REVIEWED",
                                             "submission",
                                             submissionId,
                                             auditPayload);

            Json::Value result = reviewResult(
                reviewId,
                submissionId,
                "ACCEPTED",
                bountyId,
                nextBountyStatus,
                payout.grants.empty() ? "" : payout.grants[0].grantId,
                payout.ledgerTransactionId,
                rewardAmount);
            result["paid_amount"] = money(payout.paid);
            result["grant_count"] = money(
                static_cast<std::int64_t>(payout.grants.size()));
            result["milestone_id"] =
                milestoneId.empty() ? Json::Value::null
                                    : Json::Value(milestoneId);
            result["milestone_status"] = milestoneStatus.empty()
                                             ? Json::Value::null
                                             : Json::Value(milestoneStatus);
            Json::Value grants{Json::arrayValue};
            std::int64_t totalXp = 0;
            std::int64_t totalVerified = 0;
            for (const auto& grant : payout.grants)
            {
                Json::Value item;
                item["grant_id"] = grant.grantId;
                item["member_id"] = grant.memberId;
                item["amount"] = money(grant.amount);
                item["xp_awarded"] = money(grant.xp);
                item["verified_experience"] = money(grant.verified);
                item["reward_class"] = grant.rewardClass;
                grants.append(item);
                totalXp += grant.xp;
                totalVerified += grant.verified;
            }
            result["grants"] = grants;
            result["xp_awarded"] = money(totalXp);
            result["verified_experience"] = money(totalVerified);
            result["reward_class"] =
                payout.grants.empty() ? ""
                                      : payout.grants[0].rewardClass;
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
        if (!milestoneId.empty() && decision == "REVISION_REQUESTED")
        {
            transaction.execSqlSync(
                "UPDATE bounty_milestones SET status = 'PENDING' "
                "WHERE organization_id = $1 AND id = $2 "
                "AND status = 'SUBMITTED'",
                context.member.organizationId,
                milestoneId);
        }

        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "SUBMISSION_REVIEWED",
                                         "submission",
                                         submissionId,
                                         auditPayload);
        Json::Value result = reviewResult(reviewId,
                                          submissionId,
                                          decision,
                                          bountyId,
                                          bountyStatus,
                                          "",
                                          "",
                                          0);
        result["milestone_id"] = milestoneId.empty()
                                     ? Json::Value::null
                                     : Json::Value(milestoneId);
        return result;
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
            ? Database::client().execSqlSync(
                  sql, context.member.organizationId, limit, offset)
            : Database::client().execSqlSync(sql,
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
            ? Database::client().execSqlSync(
                  "SELECT COUNT(*) AS total FROM reward_grants rg "
                  "WHERE rg.organization_id = $1",
                  context.member.organizationId)
            : Database::client().execSqlSync(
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
