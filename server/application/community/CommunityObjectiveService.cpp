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
#include "infrastructure/database/repositories/CommunityObjectiveServiceRepository.h"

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

std::string nullableText(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? std::string()
                                : row[column].as<std::string>();
}

Progress calculateProgress(infrastructure::Transaction& transaction,
                           const dcms::infrastructure::Row& objective,
                           const std::string& memberId)
{
    auto rows =
        infrastructure::repositories::CommunityObjectiveServiceRepository::selectProgress(
            transaction,
            objective["source_type"].as<std::string>(),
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
                                      const dcms::infrastructure::Row& objective)
{
    auto rows =
        infrastructure::repositories::CommunityObjectiveServiceRepository::selectContributors(
            transaction,
            objective["source_type"].as<std::string>(),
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
                          const dcms::infrastructure::Row& row,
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
    auto rewarded = infrastructure::repositories::CommunityObjectiveServiceRepository::selectCommunityObjectiveRewards(transaction, row["id"].as<std::string>(), memberId);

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

dcms::infrastructure::Row loadObjective(infrastructure::Transaction& transaction,
                               const std::string& organizationId,
                               const std::string& id,
                               bool lock)
{
    auto rows =
        infrastructure::repositories::CommunityObjectiveServiceRepository::selectObjective(
            transaction, lock, id, organizationId);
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
        infrastructure::repositories::CommunityObjectiveServiceRepository::insertCommunityObjectiveRewards(transaction, organizationId, objectiveId, memberId, eventId);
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

    infrastructure::repositories::CommunityObjectiveServiceRepository::updateCommunityObjectives(transaction, objectiveId, static_cast<int>(progress.total));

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
            auto rows = infrastructure::repositories::CommunityObjectiveServiceRepository::query4(transaction, context.member.organizationId);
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
        auto checks = infrastructure::repositories::CommunityObjectiveServiceRepository::selectQuery5(infrastructure::Database::client(), endsAt, startsAt);
        if (checks.empty() || !checks[0]["future"].as<bool>() ||
            !checks[0]["ordered"].as<bool>())
            throw web::ApiError(422, "INVALID_FIELD",
                                "ends_at must be in the future and after starts_at");
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = infrastructure::repositories::CommunityObjectiveServiceRepository::insertCommunityObjectives(transaction, context.member.organizationId, code, title, description, sourceType, filter, static_cast<int>(threshold), static_cast<int>(rewardXp), startsAt, endsAt, context.member.id);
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
            auto updated = infrastructure::repositories::CommunityObjectiveServiceRepository::updateCommunityObjectives2(transaction, id, context.member.organizationId);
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
    bool expired = false;
    Json::Value result = infrastructure::inTransaction(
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
                auto check = infrastructure::repositories::CommunityObjectiveServiceRepository::selectQuery8(transaction, objective["ends_at"].as<std::string>());
                if (!check.empty() && check[0]["expired"].as<bool>())
                {
                    infrastructure::repositories::CommunityObjectiveServiceRepository::updateCommunityObjectives3(transaction, id);
                    expired = true;
                    return Json::Value(Json::objectValue);
                }
            }
            return completeObjective(transaction,
                                     context.member.organizationId,
                                     id,
                                     context.member.id);
        });
    if (expired)
        throw web::ApiError(409, "OBJECTIVE_EXPIRED",
                            "The objective window has ended");
    return result;
}

int CommunityObjectiveService::settleDue()
{
    auto client = infrastructure::Database::client();
    infrastructure::repositories::CommunityObjectiveServiceRepository::updateCommunityObjectives4(client);
    auto due = infrastructure::repositories::CommunityObjectiveServiceRepository::selectCommunityObjectives(client);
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
