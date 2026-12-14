#include "application/admin/AdminSystemService.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>

#include "application/admin/FeatureService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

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

Json::Value settingsJson(const drogon::orm::Row& row)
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

    auto counts = infrastructure::Database::client().execSqlSync(
        "SELECT "
        " (SELECT COUNT(*) FROM members WHERE organization_id = $1) AS members, "
        " (SELECT COUNT(*) FROM members WHERE organization_id = $1 AND status = 'ACTIVE') AS active_members, "
        " (SELECT COUNT(*) FROM wallets WHERE organization_id = $1) AS wallets, "
        " (SELECT COUNT(*) FROM ledger_transactions WHERE organization_id = $1) AS ledger_transactions, "
        " (SELECT COUNT(*) FROM sessions s JOIN members m ON m.id = s.member_id "
        "   WHERE m.organization_id = $1 AND s.expires_at > now()) AS active_sessions, "
        " (SELECT COUNT(*) FROM audit_events WHERE organization_id = $1) AS audit_events",
        context.member.organizationId);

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

    auto migrations = infrastructure::Database::client().execSqlSync(
        "SELECT COUNT(*) AS applied FROM schema_migrations");
    value["migrations_applied"] = migrations.empty()
                                      ? 0
                                      : migrations[0]["applied"].as<int>();

    std::int64_t size = 0;
    if (sqlite)
    {
        auto pages = infrastructure::Database::client().execSqlSync(
            "PRAGMA page_count");
        auto pageSize = infrastructure::Database::client().execSqlSync(
            "PRAGMA page_size");
        if (!pages.empty() && !pageSize.empty())
            size = pages[0]["page_count"].as<std::int64_t>() *
                   pageSize[0]["page_size"].as<std::int64_t>();
    }
    else
    {
        auto sizes = infrastructure::Database::client().execSqlSync(
            "SELECT pg_database_size(current_database()) AS bytes");
        if (!sizes.empty())
            size = sizes[0]["bytes"].as<std::int64_t>();
    }
    value["database_bytes"] = static_cast<Json::Int64>(size);

    auto integrity = infrastructure::Database::client().execSqlSync(
        sqlite ? "PRAGMA integrity_check"
               : "SELECT 'ok' AS integrity_check");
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
    auto rows = infrastructure::Database::client().execSqlSync(
        std::string("SELECT a.id::text AS id, a.seq, a.event_type, "
                    "       a.reference_type, a.reference_id::text AS reference_id, "
                    "       a.payload::text AS payload, m.username AS actor_username, ") +
        web::sqlUtc("a.created_at") +
        " AS created_at "
        "FROM audit_events a LEFT JOIN members m ON m.id = a.actor_member_id "
        "WHERE a.organization_id = $1 "
        "ORDER BY a.seq DESC LIMIT $2 OFFSET $3",
        context.member.organizationId,
        static_cast<std::int64_t>(capped),
        static_cast<std::int64_t>(std::max(0, offset)));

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
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT * FROM organization_settings WHERE organization_id = $1",
        context.member.organizationId);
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
            auto rows = transaction.execSqlSync(
                "SELECT * FROM organization_settings WHERE organization_id = $1 FOR UPDATE",
                context.member.organizationId);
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

            transaction.execSqlSync(
                "UPDATE organization_settings SET "
                "procurement_budget_usd_cents = $2, index_window_days = $3, "
                "index_min_trades = $4, index_min_categories = $5, "
                "index_min_members = $6, quorum_bps = $7, "
                "issuance_threshold_bps = $8, extraordinary_threshold_bps = $9, "
                "retirement_threshold_bps = $10, xp_rate_milli = $11, "
                "updated_at = now() WHERE organization_id = $1",
                context.member.organizationId,
                budget,
                window,
                minTrades,
                minCategories,
                minMembers,
                quorum,
                issuance,
                extraordinary,
                retirement,
                xpRate);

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
    const std::string filter =
        " FROM members m WHERE m.organization_id = $1 "
        " AND ($2 = '' OR lower(m.username) LIKE '%' || lower($2) || '%' "
        "      OR lower(m.display_name) LIKE '%' || lower($2) || '%') "
        " AND ($3 = '' OR m.status = $3) "
        " AND ($4 = '' OR EXISTS (SELECT 1 FROM member_roles r "
        "      WHERE r.member_id = m.id AND r.role_code = $4)) ";

    auto totals = infrastructure::Database::client().execSqlSync(
        "SELECT COUNT(*) AS total" + filter,
        context.member.organizationId, query, status, role);
    auto rows = infrastructure::Database::client().execSqlSync(
        std::string("SELECT m.id::text AS id, m.username, m.display_name, "
                    "       m.status, m.mfa_enabled, ") +
        web::sqlUtc("m.created_at") +
        " AS created_at, "
        " (SELECT string_agg(r.role_code, ',' ORDER BY r.role_code) "
        "  FROM member_roles r WHERE r.member_id = m.id) AS roles" +
        filter +
        " ORDER BY m.created_at, m.id LIMIT $5 OFFSET $6",
        context.member.organizationId, query, status, role,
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
            auto target = transaction.execSqlSync(
                "SELECT id::text AS id, username FROM members "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                memberId, context.member.organizationId);
            if (target.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");

            auto current = transaction.execSqlSync(
                "SELECT role_code FROM member_roles WHERE member_id = $1 "
                "ORDER BY role_code",
                memberId);
            Json::Value before(Json::arrayValue);
            bool hadAdmin = false;
            for (const auto& row : current)
            {
                const std::string code = row["role_code"].as<std::string>();
                before.append(code);
                hadAdmin = hadAdmin || code == "ADMIN";
            }
            const bool keepsAdmin =
                std::find(roles.begin(), roles.end(), "ADMIN") != roles.end();
            if (hadAdmin && !keepsAdmin)
            {
                auto admins = transaction.execSqlSync(
                    "SELECT COUNT(*) AS admins FROM member_roles r "
                    "JOIN members m ON m.id = r.member_id "
                    "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' "
                    "AND r.role_code = 'ADMIN'",
                    context.member.organizationId);
                const int count = admins.empty() ? 0 : admins[0]["admins"].as<int>();
                if (count <= 1)
                    throw web::ApiError(409, "LAST_ADMIN",
                                        "The last active administrator cannot lose the ADMIN role");
            }

            transaction.execSqlSync(
                "DELETE FROM member_roles WHERE member_id = $1", memberId);
            for (const auto& code : roles)
            {
                transaction.execSqlSync(
                    "INSERT INTO member_roles (member_id, role_code, granted_by) "
                    "VALUES ($1, $2, $3)",
                    memberId, code, context.member.id);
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
