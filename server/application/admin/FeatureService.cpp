#include "application/admin/FeatureService.h"

#include <chrono>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <unordered_map>

#include "application/admin/FeatureRegistry.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

struct Snapshot
{
    std::unordered_map<std::string, bool> enabled;
    std::chrono::steady_clock::time_point loaded{};
};

std::shared_mutex gMutex;
Snapshot gSnapshot;

bool exemptFromMaintenance(const std::string& path)
{
    return path.rfind("/api/v1/admin", 0) == 0 ||
           path.rfind("/api/v1/auth", 0) == 0 ||
           path.rfind("/api/v1/features", 0) == 0 ||
           path.rfind("/api/v1/health", 0) == 0;
}

void loadLocked()
{
    Snapshot next;
    for (const auto& definition : featureDefinitions())
        next.enabled[definition.code] = definition.enabledByDefault;

    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT code, enabled FROM feature_flags");
    for (const auto& row : rows)
        next.enabled[row["code"].as<std::string>()] = row["enabled"].as<bool>();
    next.loaded = std::chrono::steady_clock::now();
    gSnapshot = std::move(next);
}

Snapshot snapshot()
{
    {
        std::shared_lock<std::shared_mutex> lock(gMutex);
        if (std::chrono::steady_clock::now() - gSnapshot.loaded <
            std::chrono::seconds(5))
            return gSnapshot;
    }
    std::unique_lock<std::shared_mutex> lock(gMutex);
    if (std::chrono::steady_clock::now() - gSnapshot.loaded >=
        std::chrono::seconds(5))
        loadLocked();
    return gSnapshot;
}

}  // namespace

Json::Value FeatureService::publicMap()
{
    Json::Value result(Json::objectValue);
    const Snapshot state = snapshot();
    for (const auto& definition : featureDefinitions())
    {
        auto found = state.enabled.find(definition.code);
        result[definition.code] = found != state.enabled.end() && found->second;
    }
    return result;
}

Json::Value FeatureService::list()
{
    const Snapshot state = snapshot();
    auto rows = infrastructure::Database::client().execSqlSync(
        std::string("SELECT f.code, f.enabled, f.reason, ") +
        web::sqlUtc("f.updated_at") +
        " AS updated_at, m.username AS updated_by "
        "FROM feature_flags f LEFT JOIN members m ON m.id = f.updated_by");

    struct Stored
    {
        bool enabled{true};
        std::string reason;
        std::string updatedAt;
        std::string updatedBy;
        bool hasUpdatedAt{false};
        bool hasUpdatedBy{false};
    };
    std::unordered_map<std::string, Stored> stored;
    for (const auto& row : rows)
    {
        Stored entry;
        entry.enabled = row["enabled"].as<bool>();
        entry.reason = row["reason"].as<std::string>();
        entry.hasUpdatedAt = !row["updated_at"].isNull();
        if (entry.hasUpdatedAt)
            entry.updatedAt = row["updated_at"].as<std::string>();
        entry.hasUpdatedBy = !row["updated_by"].isNull();
        if (entry.hasUpdatedBy)
            entry.updatedBy = row["updated_by"].as<std::string>();
        stored[row["code"].as<std::string>()] = std::move(entry);
    }

    Json::Value items(Json::arrayValue);
    for (const auto& definition : featureDefinitions())
    {
        Json::Value item;
        item["code"] = definition.code;
        item["label"] = definition.label;
        item["description"] = definition.description;
        item["category"] = definition.category;
        item["can_disable"] = definition.canDisable;
        auto found = state.enabled.find(definition.code);
        item["enabled"] = found != state.enabled.end() && found->second;
        item["reason"] = "";
        item["updated_at"] = Json::Value::null;
        item["updated_by"] = Json::Value::null;
        auto row = stored.find(definition.code);
        if (row != stored.end())
        {
            item["reason"] = row->second.reason;
            if (row->second.hasUpdatedAt)
                item["updated_at"] = row->second.updatedAt;
            if (row->second.hasUpdatedBy)
                item["updated_by"] = row->second.updatedBy;
        }
        items.append(item);
    }
    return items;
}

Json::Value FeatureService::update(const AuthContext& context,
                                   const std::string& code,
                                   bool enabled,
                                   const std::string& reason)
{
    web::requireRole(context, "ADMIN");
    web::requireVerifiedMfa(context);
    const FeatureDefinition* definition = findFeature(code);
    if (definition == nullptr)
        throw web::ApiError(404, "FEATURE_NOT_FOUND", "Unknown feature");
    if (!definition->canDisable)
        throw web::ApiError(409, "FEATURE_REQUIRED",
                            "This feature cannot be disabled");

    infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) {
            transaction.execSqlSync(
                "INSERT INTO feature_flags (code, enabled, updated_by, "
                "updated_at, reason) VALUES ($1, $2, $3, now(), $4) "
                "ON CONFLICT (code) DO UPDATE SET "
                "enabled = EXCLUDED.enabled, updated_by = EXCLUDED.updated_by, "
                "updated_at = EXCLUDED.updated_at, reason = EXCLUDED.reason",
                code,
                enabled,
                context.member.id,
                reason);
            Json::Value payload;
            payload["enabled"] = enabled;
            payload["reason"] = reason;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             enabled ? "FEATURE_ENABLED"
                                                     : "FEATURE_DISABLED",
                                             "feature",
                                             code,
                                             payload);
        });

    invalidate();
    Json::Value item;
    item["code"] = code;
    item["enabled"] = enabled;
    item["reason"] = reason;
    return item;
}

bool FeatureService::isEnabled(const std::string& code)
{
    if (code.empty())
        return true;
    const Snapshot& state = snapshot();
    auto found = state.enabled.find(code);
    if (found != state.enabled.end())
        return found->second;
    const FeatureDefinition* definition = findFeature(code);
    return definition == nullptr || definition->enabledByDefault;
}

bool FeatureService::maintenanceMode()
{
    return isEnabled("maintenance_mode");
}

bool FeatureService::allows(const std::string& path)
{
    if (path.rfind("/api/", 0) != 0)
        return true;
    if (exemptFromMaintenance(path))
        return true;

    const Snapshot& state = snapshot();
    auto maintenance = state.enabled.find("maintenance_mode");
    if (maintenance != state.enabled.end() && maintenance->second)
        return false;

    const FeatureDefinition* feature = featureForPath(path);
    if (feature == nullptr)
        return true;
    auto found = state.enabled.find(feature->code);
    return found == state.enabled.end() || found->second;
}

void FeatureService::invalidate()
{
    std::unique_lock<std::shared_mutex> lock(gMutex);
    gSnapshot.loaded = std::chrono::steady_clock::time_point{};
}

}  // namespace dcms::application
