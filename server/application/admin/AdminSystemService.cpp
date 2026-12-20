#include "application/admin/AdminSystemService.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>

#include "application/admin/FeatureService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/AdminSystemServiceRepository.h"

namespace dcms::application {
namespace {

const std::set<std::string>& knownRoles()
{
    static const std::set<std::string> roles = {
        "ADMIN",       "DMC_MEMBER", "EVALUATOR",     "MARKET_ADMIN",
        "BOUNTY_REVIEWER", "AUDITOR", "MEMBER",       "ARCHIVE_ADMIN",
        "TREASURY_ADMIN",  "APPEAL_REVIEWER", "MODERATOR"};
    return roles;
}

const std::set<std::string>& assignableRoles()
{
    static const std::set<std::string> roles = {
        "MARKET_ADMIN", "BOUNTY_REVIEWER", "AUDITOR", "MEMBER"};
    return roles;
}

std::int64_t intField(const Json::Value& body,
                      const char* name,
                      std::int64_t minimum,
                      std::int64_t maximum,
                      std::int64_t fallback)
{
    if (!body.isMember(name))
        return fallback;
    const Json::Value& value = body[name];
    if (!value.isIntegral())
        throw web::ApiError(400, "INVALID_FIELD",
                            std::string(name) + " must be an integer");
    const std::int64_t number = value.asInt64();
    if (number < minimum || number > maximum)
        throw web::ApiError(400, "INVALID_FIELD",
                            std::string(name) + " is out of range");
    return number;
}

Json::Value settingsJson(const dcms::infrastructure::Row& row)
{
    Json::Value value;
    value["procurement_budget_usd_cents"] =
        static_cast<Json::Int64>(
            row["procurement_budget_usd_cents"].as<std::int64_t>());
    value["index_window_days"] = row["index_window_days"].as<int>();
    value["index_min_trades"] = row["index_min_trades"].as<int>();
    value["index_min_categories"] = row["index_min_categories"].as<int>();
    value["index_min_members"] = row["index_min_members"].as<int>();
    value["quorum_bps"] = row["quorum_bps"].as<int>();
    value["issuance_threshold_bps"] =
        row["issuance_threshold_bps"].as<int>();
    value["extraordinary_threshold_bps"] =
        row["extraordinary_threshold_bps"].as<int>();
    value["retirement_threshold_bps"] =
        row["retirement_threshold_bps"].as<int>();
    value["xp_rate_milli"] = row["xp_rate_milli"].as<int>();
    value["opening_reference_usd_cents_per_dc"] =
        static_cast<Json::Int64>(
            row["opening_reference_usd_cents_per_dc"].as<std::int64_t>());
    return value;
}

Json::Value parsePayload(const std::string& text)
{
    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    Json::Value value;
    std::string errors;
    if (text.empty() ||
        !reader->parse(text.data(), text.data() + text.size(), &value, &errors))
        return Json::Value::null;
    return value;
}

std::vector<std::string> roleList(const Json::Value& body)
{
    if (!body.isMember("roles") || !body["roles"].isArray())
        throw web::ApiError(400, "INVALID_FIELD", "roles must be an array");
    std::vector<std::string> roles;
    for (const auto& role : body["roles"])
    {
        if (!role.isString())
            throw web::ApiError(400, "INVALID_FIELD",
                                "roles must contain strings");
        const std::string code = role.asString();
        if (knownRoles().count(code) == 0)
            throw web::ApiError(400, "INVALID_FIELD",
                                "unknown role: " + code);
        roles.push_back(code);
    }
    std::sort(roles.begin(), roles.end());
    roles.erase(std::unique(roles.begin(), roles.end()), roles.end());
    return roles;
}

}  // namespace

Json::Value AdminSystemService::overview(const AuthContext& context)
{
    web::requireAnyRole(context, {"ADMIN", "AUDITOR"});
    const bool sqlite = infrastructure::Database::isSqlite();

    auto counts = infrastructure::repositories::AdminSystemServiceRepository::selectMembers(infrastructure::Database::client(), context.member.organizationId);

    Json::Value value;
    value["engine"] =
        infrastructure::dialectName(infrastructure::Database::dialect());
    value["members"] = 0;
    value["active_members"] = 0;
    value["wallets"] = 0;
    value["ledger_transactions"] = 0;
    value["active_sessions"] = 0;
    value["audit_events"] = 0;
    if (!counts.empty())
    {
        const auto& row = counts[0];
        value["members"] = static_cast<Json::Int64>(row["members"].as<std::int64_t>());
        value["active_members"] =
            static_cast<Json::Int64>(row["active_members"].as<std::int64_t>());
        value["wallets"] = static_cast<Json::Int64>(row["wallets"].as<std::int64_t>());
        value["ledger_transactions"] =
            static_cast<Json::Int64>(row["ledger_transactions"].as<std::int64_t>());
        value["active_sessions"] =
            static_cast<Json::Int64>(row["active_sessions"].as<std::int64_t>());
        value["audit_events"] =
            static_cast<Json::Int64>(row["audit_events"].as<std::int64_t>());
    }

    auto migrations = infrastructure::repositories::AdminSystemServiceRepository::selectSchemaMigrations(infrastructure::Database::client());
    value["migrations_applied"] = migrations.empty()
                                      ? 0
                                      : migrations[0]["applied"].as<int>();

    std::int64_t size = 0;
    if (sqlite)
    {
        auto pages = infrastructure::repositories::AdminSystemServiceRepository::query3(infrastructure::Database::client());
        auto pageSize = infrastructure::repositories::AdminSystemServiceRepository::query4(infrastructure::Database::client());
        if (!pages.empty() && !pageSize.empty())
            size = pages[0]["page_count"].as<std::int64_t>() *
                   pageSize[0]["page_size"].as<std::int64_t>();
    }
    else
    {
        auto sizes = infrastructure::repositories::AdminSystemServiceRepository::selectQuery5(infrastructure::Database::client());
        if (!sizes.empty())
            size = sizes[0]["bytes"].as<std::int64_t>();
    }
    value["database_bytes"] = static_cast<Json::Int64>(size);

    auto integrity =
        infrastructure::repositories::AdminSystemServiceRepository::pragmaIntegrity(
            infrastructure::Database::client());
    value["integrity"] =
        integrity.empty() ? "unknown"
                          : integrity[0]["integrity_check"].as<std::string>();

    Json::Value flags = FeatureService::publicMap();
    int disabled = 0;
    for (const auto& name : flags.getMemberNames())
    {
        if (name == "maintenance_mode")
            continue;
        if (!flags[name].asBool())
            ++disabled;
    }
    value["disabled_features"] = disabled;
    value["maintenance_mode"] = flags.get("maintenance_mode", false).asBool();

    auto audit = auditEvents(context, 5, 0);
    value["recent_audit"] = audit;
    return value;
}

Json::Value AdminSystemService::auditEvents(const AuthContext& context,
                                            int limit,
                                            int offset)
{
    web::requireAnyRole(context, {"ADMIN", "AUDITOR"});
    const int capped = std::max(1, std::min(limit, 200));
    auto rows = infrastructure::repositories::AdminSystemServiceRepository::selectAuditEvents(infrastructure::Database::client(), context.member.organizationId, static_cast<std::int64_t>(capped), static_cast<std::int64_t>(std::max(0, offset)));

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["seq"] = static_cast<Json::Int64>(row["seq"].as<std::int64_t>());
        item["event_type"] = row["event_type"].as<std::string>();
        if (row["reference_type"].isNull())
            item["reference_type"] = Json::Value::null;
        else
            item["reference_type"] = row["reference_type"].as<std::string>();
        if (row["reference_id"].isNull())
            item["reference_id"] = Json::Value::null;
        else
            item["reference_id"] = row["reference_id"].as<std::string>();
        if (row["actor_username"].isNull())
            item["actor_username"] = Json::Value::null;
        else
            item["actor_username"] = row["actor_username"].as<std::string>();
        item["created_at"] = row["created_at"].as<std::string>();
        item["payload"] = parsePayload(
            row["payload"].isNull() ? "null" : row["payload"].as<std::string>());
        items.append(item);
    }
    return items;
}

Json::Value AdminSystemService::settings(const AuthContext& context)
{
    web::requireAnyRole(context, {"ADMIN", "AUDITOR"});
    auto rows = infrastructure::repositories::AdminSystemServiceRepository::selectOrganizationSettings(infrastructure::Database::client(), context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "SETTINGS_NOT_FOUND",
                            "Organization settings not found");
    return settingsJson(rows[0]);
}

Json::Value AdminSystemService::updateSettings(const AuthContext& context,
                                               const Json::Value& body)
{
    web::requireRole(context, "ADMIN");
    web::requireVerifiedMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::AdminSystemServiceRepository::selectOrganizationSettings2(transaction, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SETTINGS_NOT_FOUND",
                                    "Organization settings not found");
            const Json::Value before = settingsJson(rows[0]);

            const std::int64_t budget = intField(
                body, "procurement_budget_usd_cents", 0, 1000000000,
                before["procurement_budget_usd_cents"].asInt64());
            const int window = static_cast<int>(intField(
                body, "index_window_days", 1, 365,
                before["index_window_days"].asInt()));
            const int minTrades = static_cast<int>(intField(
                body, "index_min_trades", 1, 100000,
                before["index_min_trades"].asInt()));
            const int minCategories = static_cast<int>(intField(
                body, "index_min_categories", 1, 100000,
                before["index_min_categories"].asInt()));
            const int minMembers = static_cast<int>(intField(
                body, "index_min_members", 1, 100000,
                before["index_min_members"].asInt()));
            const int quorum = static_cast<int>(intField(
                body, "quorum_bps", 1, 10000, before["quorum_bps"].asInt()));
            const int issuance = static_cast<int>(intField(
                body, "issuance_threshold_bps", 1, 10000,
                before["issuance_threshold_bps"].asInt()));
            const int extraordinary = static_cast<int>(intField(
                body, "extraordinary_threshold_bps", 1, 10000,
                before["extraordinary_threshold_bps"].asInt()));
            const int retirement = static_cast<int>(intField(
                body, "retirement_threshold_bps", 1, 10000,
                before["retirement_threshold_bps"].asInt()));
            const int xpRate = static_cast<int>(intField(
                body, "xp_rate_milli", 1, 1000000,
                before["xp_rate_milli"].asInt()));

            infrastructure::repositories::AdminSystemServiceRepository::updateOrganizationSettings(transaction, context.member.organizationId, budget, window, minTrades, minCategories, minMembers, quorum, issuance, extraordinary, retirement, xpRate);

            Json::Value after;
            after["procurement_budget_usd_cents"] = static_cast<Json::Int64>(budget);
            after["index_window_days"] = window;
            after["index_min_trades"] = minTrades;
            after["index_min_categories"] = minCategories;
            after["index_min_members"] = minMembers;
            after["quorum_bps"] = quorum;
            after["issuance_threshold_bps"] = issuance;
            after["extraordinary_threshold_bps"] = extraordinary;
            after["retirement_threshold_bps"] = retirement;
            after["xp_rate_milli"] = xpRate;

            Json::Value payload;
            payload["before"] = before;
            payload["after"] = after;
            infrastructure::appendAuditEvent(
                transaction,
                context.member.organizationId,
                context.member.id,
                "ORGANIZATION_SETTINGS_UPDATED",
                "organization_settings",
                context.member.organizationId,
                payload);
            return after;
        });
}

Json::Value AdminSystemService::members(const AuthContext& context,
                                        const std::string& query,
                                        const std::string& status,
                                        const std::string& role,
                                        int limit,
                                        int offset)
{
    web::requireAnyRole(context, {"ADMIN", "AUDITOR"});
    const int capped = std::max(1, std::min(limit, 200));
    const int start = std::max(0, offset);

    auto& database = infrastructure::Database::client();
    auto totals =
        infrastructure::repositories::AdminSystemServiceRepository::countMembers(
            database, context.member.organizationId, query, status, role);
    auto rows =
        infrastructure::repositories::AdminSystemServiceRepository::pageMembers(
            database,
            context.member.organizationId,
            query,
            status,
            role,
            static_cast<std::int64_t>(capped),
            static_cast<std::int64_t>(start));

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["username"] = row["username"].as<std::string>();
        item["display_name"] = row["display_name"].as<std::string>();
        item["status"] = row["status"].as<std::string>();
        item["mfa_enabled"] = row["mfa_enabled"].as<bool>();
        item["created_at"] = row["created_at"].as<std::string>();
        Json::Value roles(Json::arrayValue);
        if (!row["roles"].isNull())
        {
            const std::string joined = row["roles"].as<std::string>();
            std::size_t begin = 0;
            while (begin <= joined.size())
            {
                const std::size_t comma = joined.find(',', begin);
                const std::string code = joined.substr(
                    begin, comma == std::string::npos ? std::string::npos
                                                      : comma - begin);
                if (!code.empty())
                    roles.append(code);
                if (comma == std::string::npos)
                    break;
                begin = comma + 1;
            }
        }
        item["roles"] = roles;
        items.append(item);
    }

    Json::Value value;
    value["items"] = items;
    value["total"] = totals.empty() ? 0 : totals[0]["total"].as<int>();
    value["limit"] = capped;
    value["offset"] = start;
    return value;
}

Json::Value AdminSystemService::setMemberRoles(const AuthContext& context,
                                               const std::string& memberId,
                                               const Json::Value& body)
{
    web::requireRole(context, "ADMIN");
    web::requireVerifiedMfa(context);
    const std::vector<std::string> roles = roleList(body);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            infrastructure::repositories::AdminSystemServiceRepository::lockOrganization(transaction, context.member.organizationId);
            auto target = infrastructure::repositories::AdminSystemServiceRepository::selectMembers2(transaction, memberId, context.member.organizationId);
            if (target.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            if (target[0]["id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_ROLE_CHANGE_FORBIDDEN",
                                    "An administrator cannot change their own roles");

            auto current = infrastructure::repositories::AdminSystemServiceRepository::selectMemberRoles(transaction, memberId);
            Json::Value before(Json::arrayValue);
            std::set<std::string> currentRoles;
            bool hadAdmin = false;
            for (const auto& row : current)
            {
                const std::string code = row["role_code"].as<std::string>();
                before.append(code);
                currentRoles.insert(code);
                hadAdmin = hadAdmin || code == "ADMIN";
            }
            const bool keepsAdmin =
                std::find(roles.begin(), roles.end(), "ADMIN") != roles.end();
            if (hadAdmin && !keepsAdmin)
            {
                auto admins = infrastructure::repositories::AdminSystemServiceRepository::selectMemberRoles2(transaction, context.member.organizationId);
                const int count = admins.empty() ? 0 : admins[0]["admins"].as<int>();
                if (count <= 1)
                    throw web::ApiError(409, "LAST_ADMIN",
                                        "The last active administrator cannot lose the ADMIN role");
            }
            for (const auto& code : roles)
            {
                if (assignableRoles().count(code) == 0 &&
                    currentRoles.count(code) == 0)
                    throw web::ApiError(403, "ROLE_NOT_ASSIGNABLE",
                                        "Role " + code +
                                            " cannot be granted by an administrator");
            }
            for (const auto& code : currentRoles)
            {
                if (assignableRoles().count(code) == 0 &&
                    std::find(roles.begin(), roles.end(), code) == roles.end())
                    throw web::ApiError(403, "ROLE_NOT_REMOVABLE",
                                        "Role " + code +
                                            " cannot be changed by an administrator");
            }

            infrastructure::repositories::AdminSystemServiceRepository::deleteMemberRoles(transaction, memberId);
            for (const auto& code : roles)
            {
                infrastructure::repositories::AdminSystemServiceRepository::insertMemberRoles(transaction, memberId, code, context.member.id);
            }

            Json::Value after(Json::arrayValue);
            for (const auto& code : roles)
                after.append(code);
            Json::Value payload;
            payload["before"] = before;
            payload["after"] = after;
            infrastructure::appendAuditEvent(
                transaction,
                context.member.organizationId,
                context.member.id,
                "MEMBER_ROLES_UPDATED",
                "member",
                memberId,
                payload);

            Json::Value value;
            value["id"] = target[0]["id"].as<std::string>();
            value["username"] = target[0]["username"].as<std::string>();
            value["roles"] = after;
            return value;
        });
}

}  // namespace dcms::application
