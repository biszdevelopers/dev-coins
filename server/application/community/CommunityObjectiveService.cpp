#include "application/community/CommunityObjectiveService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>
#include <vector>

#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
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

struct Progress
{
    long long total = 0;
    long long contributors = 0;
    long long own = 0;
};

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

std::string nullableText(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? std::string()
                                : row[column].as<std::string>();
}

std::string progressSql(const std::string& sourceType)
{
    if (sourceType == "BOUNTY_ACCEPTED")
        return "SELECT COUNT(*) AS total, "
               "COUNT(DISTINCT rg.member_id) AS contributors, "
               "SUM(CASE WHEN rg.member_id = $4 THEN 1 ELSE 0 END) AS own "
               "FROM reward_grants rg "
               "JOIN bounties b ON b.id = rg.bounty_id "
               "WHERE rg.organization_id = $1 "
               "AND rg.created_at >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     rg.created_at < NULLIF($3, '')::timestamptz) "
               "AND ($5 = '' OR b.category = $5)";
    if (sourceType == "ATLAS_CHALLENGE")
        return "SELECT COUNT(*) AS total, "
               "COUNT(DISTINCT s.member_id) AS contributors, "
               "SUM(CASE WHEN s.member_id = $4 THEN 1 ELSE 0 END) AS own "
               "FROM atlas_challenge_submissions s "
               "JOIN atlas_challenges c ON c.code = s.challenge_code "
               "WHERE s.organization_id = $1 AND s.status = 'ACCEPTED' "
               "AND COALESCE(s.decided_at, s.created_at) >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     COALESCE(s.decided_at, s.created_at) < "
               "         NULLIF($3, '')::timestamptz) "
               "AND ($5 = '' OR c.kind = $5)";
    return "SELECT COUNT(*) AS total, "
           "COUNT(DISTINCT p.member_id) AS contributors, "
           "SUM(CASE WHEN p.member_id = $4 THEN 1 ELSE 0 END) AS own "
           "FROM game_session_players p "
           "JOIN game_sessions gs ON gs.id = p.session_id "
           "WHERE gs.organization_id = $1 AND gs.status = 'COMPLETED' "
           "AND gs.mode <> 'SANDBOX' "
           "AND COALESCE(gs.completed_at, gs.created_at) >= $2::timestamptz "
           "AND (NULLIF($3, '') IS NULL OR "
           "     COALESCE(gs.completed_at, gs.created_at) < "
           "         NULLIF($3, '')::timestamptz) "
           "AND ($5 = '' OR gs.mode = $5)";
}

std::string contributorSql(const std::string& sourceType)
{
    if (sourceType == "BOUNTY_ACCEPTED")
        return "SELECT DISTINCT rg.member_id::text AS member_id "
               "FROM reward_grants rg "
               "JOIN bounties b ON b.id = rg.bounty_id "
               "WHERE rg.organization_id = $1 "
               "AND rg.created_at >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     rg.created_at < NULLIF($3, '')::timestamptz) "
               "AND ($4 = '' OR b.category = $4)";
    if (sourceType == "ATLAS_CHALLENGE")
        return "SELECT DISTINCT s.member_id::text AS member_id "
               "FROM atlas_challenge_submissions s "
               "JOIN atlas_challenges c ON c.code = s.challenge_code "
               "WHERE s.organization_id = $1 AND s.status = 'ACCEPTED' "
               "AND COALESCE(s.decided_at, s.created_at) >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     COALESCE(s.decided_at, s.created_at) < "
               "         NULLIF($3, '')::timestamptz) "
               "AND ($4 = '' OR c.kind = $4)";
    return "SELECT DISTINCT p.member_id::text AS member_id "
           "FROM game_session_players p "
           "JOIN game_sessions gs ON gs.id = p.session_id "
           "WHERE gs.organization_id = $1 AND gs.status = 'COMPLETED' "
           "AND gs.mode <> 'SANDBOX' "
           "AND COALESCE(gs.completed_at, gs.created_at) >= $2::timestamptz "
           "AND (NULLIF($3, '') IS NULL OR "
           "     COALESCE(gs.completed_at, gs.created_at) < "
           "         NULLIF($3, '')::timestamptz) "
           "AND ($4 = '' OR gs.mode = $4)";
}

Progress calculateProgress(infrastructure::Transaction& transaction,
                           const drogon::orm::Row& objective,
                           const std::string& memberId)
{
    auto rows = transaction.execSqlSync(
        progressSql(objective["source_type"].as<std::string>()),
        objective["organization_id"].as<std::string>(),
        objective["starts_at"].as<std::string>(),
        nullableText(objective, "ends_at"),
        memberId,
        objective["source_filter"].as<std::string>());
    Progress progress;
    if (!rows.empty())
    {
        progress.total = rows[0]["total"].as<long long>();
        progress.contributors = rows[0]["contributors"].as<long long>();
        progress.own = rows[0]["own"].as<long long>();
    }
    return progress;
}

std::vector<std::string> contributors(infrastructure::Transaction& transaction,
                                      const drogon::orm::Row& objective)
{
    auto rows = transaction.execSqlSync(
        contributorSql(objective["source_type"].as<std::string>()),
        objective["organization_id"].as<std::string>(),
        objective["starts_at"].as<std::string>(),
        nullableText(objective, "ends_at"),
        objective["source_filter"].as<std::string>());
    std::vector<std::string> members;
    for (const auto& row : rows)
        members.push_back(row["member_id"].as<std::string>());
    return members;
}

Json::Value objectiveJson(infrastructure::Transaction& transaction,
                          const drogon::orm::Row& row,
                          const std::string& memberId)
{
    const std::string status = row["status"].as<std::string>();
    Progress progress;
    if (status == "COMPLETED")
    {
        progress.total = row["completed_count"].as<long long>();
        progress.contributors = row["rewarded_count"].as<long long>();
    }
    else
    {
        progress = calculateProgress(transaction, row, memberId);
    }
    auto rewarded = transaction.execSqlSync(
        "SELECT 1 FROM community_objective_rewards "
        "WHERE objective_id = $1 AND member_id = $2",
        row["id"].as<std::string>(),
        memberId);

    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["code"] = row["code"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["source_type"] = row["source_type"].as<std::string>();
    item["source_filter"] = row["source_filter"].as<std::string>();
    item["threshold"] = row["threshold"].as<int>();
    item["reward_xp"] = row["reward_xp"].as<int>();
    item["progress"] = static_cast<Json::Int64>(progress.total);
    item["participants"] = static_cast<Json::Int64>(progress.contributors);
    item["own_contribution"] = static_cast<Json::Int64>(progress.own);
    item["own_rewarded"] = !rewarded.empty();
    item["rewards_awarded"] = row["rewarded_count"].as<int>();
    item["starts_at"] = row["starts_at"].as<std::string>();
    item["ends_at"] = row["ends_at"].isNull()
                          ? Json::Value::null
                          : Json::Value(row["ends_at"].as<std::string>());
    item["status"] = status;
    item["completed_count"] = row["completed_count"].as<int>();
    item["completed_at"] = row["completed_at"].isNull()
                               ? Json::Value::null
                               : Json::Value(row["completed_at"].as<std::string>());
    item["created_by"] = row["created_by"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

std::string objectiveSelect()
{
    return "SELECT o.id::text AS id, o.organization_id::text AS organization_id, "
           "o.code, o.title, o.description, o.source_type, o.source_filter, "
           "o.threshold, o.reward_xp, o.starts_at::text AS starts_at, "
           "o.ends_at::text AS ends_at, o.status, o.completed_count, "
           "o.completed_at::text AS completed_at, o.created_at::text AS created_at, "
           "creator.username AS created_by, "
           "(SELECT COUNT(*) FROM community_objective_rewards r "
           " WHERE r.objective_id = o.id) AS rewarded_count "
           "FROM community_objectives o "
           "JOIN members creator ON creator.id = o.created_by ";
}

drogon::orm::Row loadObjective(infrastructure::Transaction& transaction,
                               const std::string& organizationId,
                               const std::string& id,
                               bool lock)
{
    auto rows = transaction.execSqlSync(
        objectiveSelect() + "WHERE o.id = $1 AND o.organization_id = $2" +
            (lock ? " FOR UPDATE OF o" : ""),
        id,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "OBJECTIVE_NOT_FOUND", "Objective not found");
    return rows[0];
}

void requireAdministrator(const AuthContext& context)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may manage community objectives");
    web::requireVerifiedMfa(context);
}

Json::Value completeObjective(infrastructure::Transaction& transaction,
                              const std::string& organizationId,
                              const std::string& objectiveId,
                              const std::string& actorId)
{
    const auto objective = loadObjective(transaction, organizationId, objectiveId, true);
    if (objective["status"].as<std::string>() != "ACTIVE")
        return objectiveJson(transaction, objective, actorId);

    const Progress progress = calculateProgress(transaction, objective, actorId);
    if (progress.total < objective["threshold"].as<int>())
        return objectiveJson(transaction, objective, actorId);

    const auto members = contributors(transaction, objective);
    const int rewardXp = objective["reward_xp"].as<int>();
    for (const auto& memberId : members)
    {
        std::int64_t eventId = 0;
        XpService::appendEvent(transaction,
                               organizationId,
                               memberId,
                               rewardXp,
                               0,
                               "COMMUNITY_OBJECTIVE",
                               "Community objective: " +
                                   objective["title"].as<std::string>(),
                               "COMMUNITY_OBJECTIVE",
                               objectiveId,
                               actorId,
                               &eventId);
        transaction.execSqlSync(
            "INSERT INTO community_objective_rewards "
            "(organization_id, objective_id, member_id, xp_event_id) "
            "VALUES ($1, $2, $3, $4)",
            organizationId,
            objectiveId,
            memberId,
            eventId);
        NotificationService::notify(
            transaction,
            organizationId,
            memberId,
            "COMMUNITY_OBJECTIVE",
            "Community objective completed",
            objective["title"].as<std::string>() + " reached its goal. " +
                std::to_string(rewardXp) + " XP was awarded.",
            "community_objective",
            objectiveId);
    }

    transaction.execSqlSync(
        "UPDATE community_objectives SET status = 'COMPLETED', "
        "completed_count = $2, completed_at = now() WHERE id = $1",
        objectiveId,
        static_cast<int>(progress.total));

    Json::Value payload;
    payload["objective_id"] = objectiveId;
    payload["threshold"] = objective["threshold"].as<int>();
    payload["completed_count"] = static_cast<Json::Int64>(progress.total);
    payload["rewarded_members"] = static_cast<Json::Int64>(members.size());
    payload["reward_xp"] = rewardXp;
    infrastructure::appendAuditEvent(transaction,
                                     organizationId,
                                     actorId,
                                     "COMMUNITY_OBJECTIVE_COMPLETED",
                                     "community_objective",
                                     objectiveId,
                                     payload);
    return objectiveJson(transaction,
                         loadObjective(transaction, organizationId, objectiveId, false),
                         actorId);
}

}  // namespace

Json::Value CommunityObjectiveService::list(const AuthContext& context)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                objectiveSelect() +
                    "WHERE o.organization_id = $1 "
                    "ORDER BY o.created_at DESC LIMIT 100",
                context.member.organizationId);
            Json::Value items(Json::arrayValue);
            for (const auto& row : rows)
                items.append(objectiveJson(transaction, row, context.member.id));
            Json::Value result;
            result["items"] = items;
            result["can_manage"] = context.member.hasRole("ADMIN");
            return result;
        });
}

Json::Value CommunityObjectiveService::create(const AuthContext& context,
                                              const Json::Value& body)
{
    requireAdministrator(context);
    const std::string code = web::requireString(body, "code", 80);
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string title = web::requireString(body, "title", 200);
    const std::string description = web::optionalString(body, "description");
    const std::string sourceType =
        upperCopy(web::requireString(body, "source_type", 30));
    if (sourceType != "BOUNTY_ACCEPTED" && sourceType != "ATLAS_CHALLENGE" &&
        sourceType != "BUILD_LAB_COMPLETED")
        throw web::ApiError(422, "INVALID_FIELD", "invalid source type");
    std::string filter = web::optionalString(body, "source_filter");
    if (sourceType != "BOUNTY_ACCEPTED")
        filter = upperCopy(filter);
    const std::int64_t threshold = web::optionalInt64(body, "threshold", 1);
    if (threshold < 1 || threshold > 100000)
        throw web::ApiError(422, "INVALID_FIELD",
                            "threshold must be between 1 and 100000");
    const std::int64_t rewardXp = web::optionalInt64(body, "reward_xp", 100);
    if (rewardXp < 100 || rewardXp > 400)
        throw web::ApiError(422, "INVALID_FIELD",
                            "reward_xp must be between 100 and 400");
    const std::string startsAt = web::optionalString(body, "starts_at");
    const std::string endsAt = web::optionalString(body, "ends_at");
    for (const auto* value : {&startsAt, &endsAt})
    {
        if (!value->empty() &&
            !std::regex_match(*value, kIsoTimestampPattern))
            throw web::ApiError(422, "INVALID_FIELD",
                                "objective dates must use ISO 8601");
    }
    if (!endsAt.empty())
    {
        auto checks = infrastructure::Database::client().execSqlSync(
            "SELECT ($1::timestamptz > now()) AS future, "
            "($2 = '' OR $1::timestamptz > $2::timestamptz) AS ordered",
            endsAt,
            startsAt);
        if (checks.empty() || !checks[0]["future"].as<bool>() ||
            !checks[0]["ordered"].as<bool>())
            throw web::ApiError(422, "INVALID_FIELD",
                                "ends_at must be in the future and after starts_at");
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = transaction.execSqlSync(
                "INSERT INTO community_objectives "
                "(organization_id, code, title, description, source_type, "
                " source_filter, threshold, reward_xp, starts_at, ends_at, "
                " created_by) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, "
                "        COALESCE(NULLIF($9, '')::timestamptz, now()), "
                "        NULLIF($10, '')::timestamptz, $11) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                code,
                title,
                description,
                sourceType,
                filter,
                static_cast<int>(threshold),
                static_cast<int>(rewardXp),
                startsAt,
                endsAt,
                context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "OBJECTIVE_FAILED",
                                    "Could not create the objective");
            Json::Value payload;
            payload["objective_id"] = inserted[0]["id"].as<std::string>();
            payload["code"] = code;
            payload["source_type"] = sourceType;
            payload["threshold"] = static_cast<Json::Int64>(threshold);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "COMMUNITY_OBJECTIVE_CREATED",
                                             "community_objective",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            return objectiveJson(
                transaction,
                loadObjective(transaction,
                              context.member.organizationId,
                              inserted[0]["id"].as<std::string>(),
                              false),
                context.member.id);
        });
}

Json::Value CommunityObjectiveService::cancel(const AuthContext& context,
                                              const std::string& id)
{
    requireAdministrator(context);
    if (!std::regex_match(id, kIdPattern))
        throw web::ApiError(404, "OBJECTIVE_NOT_FOUND", "Objective not found");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE community_objectives SET status = 'CANCELLED' "
                "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' "
                "RETURNING id::text",
                id,
                context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "OBJECTIVE_NOT_ACTIVE",
                                    "Only an active objective can be cancelled");
            Json::Value payload;
            payload["objective_id"] = id;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "COMMUNITY_OBJECTIVE_CANCELLED",
                                             "community_objective",
                                             id,
                                             payload);
            return objectiveJson(
                transaction,
                loadObjective(transaction,
                              context.member.organizationId,
                              id,
                              false),
                context.member.id);
        });
}

Json::Value CommunityObjectiveService::settle(const AuthContext& context,
                                              const std::string& id)
{
    requireAdministrator(context);
    if (!std::regex_match(id, kIdPattern))
        throw web::ApiError(404, "OBJECTIVE_NOT_FOUND", "Objective not found");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto objective =
                loadObjective(transaction, context.member.organizationId, id, true);
            const std::string status = objective["status"].as<std::string>();
            if (status == "COMPLETED")
                return objectiveJson(transaction, objective, context.member.id);
            if (status != "ACTIVE")
                throw web::ApiError(409, "OBJECTIVE_NOT_ACTIVE",
                                    "The objective is not active");
            if (!objective["ends_at"].isNull())
            {
                auto expired = transaction.execSqlSync(
                    "SELECT $1::timestamptz <= now() AS expired",
                    objective["ends_at"].as<std::string>());
                if (!expired.empty() && expired[0]["expired"].as<bool>())
                {
                    transaction.execSqlSync(
                        "UPDATE community_objectives SET status = 'EXPIRED' "
                        "WHERE id = $1 AND status = 'ACTIVE'",
                        id);
                    throw web::ApiError(409, "OBJECTIVE_EXPIRED",
                                        "The objective window has ended");
                }
            }
            return completeObjective(transaction,
                                     context.member.organizationId,
                                     id,
                                     context.member.id);
        });
}

int CommunityObjectiveService::settleDue()
{
    auto client = infrastructure::Database::client();
    client.execSqlSync(
        "UPDATE community_objectives SET status = 'EXPIRED' "
        "WHERE status = 'ACTIVE' AND ends_at IS NOT NULL AND ends_at <= now()");
    auto due = client.execSqlSync(
        "SELECT id::text AS id, organization_id::text AS organization_id, "
        "created_by::text AS created_by FROM community_objectives "
        "WHERE status = 'ACTIVE' AND (ends_at IS NULL OR ends_at > now()) "
        "ORDER BY starts_at LIMIT 20");
    int completed = 0;
    for (const auto& row : due)
    {
        try
        {
            infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
                const auto before =
                    loadObjective(transaction,
                                  row["organization_id"].as<std::string>(),
                                  row["id"].as<std::string>(),
                                  true);
                if (before["status"].as<std::string>() != "ACTIVE")
                    return;
                const Progress progress =
                    calculateProgress(transaction,
                                      before,
                                      row["created_by"].as<std::string>());
                if (progress.total < before["threshold"].as<int>())
                    return;
                const auto result = completeObjective(
                    transaction,
                    row["organization_id"].as<std::string>(),
                    row["id"].as<std::string>(),
                    row["created_by"].as<std::string>());
                if (result["status"].as<std::string>() == "COMPLETED")
                    ++completed;
            });
        }
        catch (const std::exception&)
        {
            // The next scheduler tick retries.
        }
    }
    return completed;
}

}  // namespace dcms::application
