#include "application/admin/AdminService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "application/xp/XpService.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kUsernamePattern(R"(^[a-z0-9_.-]{3,40}$)");
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");

bool looksLikeId(const std::string& value)
{
    return std::regex_match(value, kIdPattern);
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

const std::set<std::string>& assignableRoles()
{
    // Monetary and evaluator roles are deliberately not grantable through the
    // operational member-creation endpoint. Initial DMC seats are provisioned
    // by the deployment bootstrap and must not be manufacturable by an ADMIN.
    static const std::set<std::string> roles = {
        "MARKET_ADMIN", "BOUNTY_REVIEWER", "AUDITOR", "MEMBER"};
    return roles;
}

Json::Value complaintJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["member_username"] = row["member_username"].as<std::string>();
    item["subject"] = row["subject"].as<std::string>();
    item["body"] = row["body"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["resolution"] = row["resolution"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    if (row["resolved_by"].isNull())
        item["resolved_by"] = Json::Value::null;
    else
        item["resolved_by"] = row["resolved_by"].as<std::string>();
    if (row["resolved_by_username"].isNull())
        item["resolved_by_username"] = Json::Value::null;
    else
        item["resolved_by_username"] = row["resolved_by_username"].as<std::string>();
    if (row["resolved_at"].isNull())
        item["resolved_at"] = Json::Value::null;
    else
        item["resolved_at"] = row["resolved_at"].as<std::string>();
    return item;
}

const char* complaintSelect()
{
    return "SELECT c.id::text AS id, c.member_id::text AS member_id, "
           "       m.username AS member_username, c.subject, c.body, c.status, "
           "       c.resolution, c.resolved_by::text AS resolved_by, "
           "       ru.username AS resolved_by_username, ";
}

std::string complaintSelectSql()
{
    return std::string(complaintSelect()) + web::sqlUtc("c.created_at") +
           " AS created_at, " + web::sqlUtc("c.resolved_at") +
           " AS resolved_at "
           "FROM complaints c "
           "JOIN members m ON m.id = c.member_id "
           "LEFT JOIN members ru ON ru.id = c.resolved_by ";
}

// Public endpoints have no session. They serve the configured public
// organisation, or the only organisation when exactly one exists.
std::string publicOrganizationId()
{
    const char* configured = std::getenv("DCMS_PUBLIC_ORG_SLUG");
    if (configured != nullptr && *configured != '\0')
    {
        auto rows = infrastructure::Database::client().execSqlSync(
            "SELECT id::text FROM organizations WHERE slug = $1",
            std::string(configured));
        if (rows.empty())
            throw web::ApiError(404, "ORGANIZATION_NOT_FOUND",
                                "Public organisation is not configured");
        return rows[0]["id"].as<std::string>();
    }

    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT id::text FROM organizations ORDER BY created_at ASC LIMIT 2");
    if (rows.size() != 1)
        throw web::ApiError(
            409,
            "PUBLIC_ORGANIZATION_REQUIRED",
            "Set DCMS_PUBLIC_ORG_SLUG to choose the organisation for public data");
    return rows[0]["id"].as<std::string>();
}

}  // namespace

Json::Value AdminService::listMembers(const AuthContext& context)
{
    web::requireAnyRole(context,
                        {"ADMIN", "DMC_MEMBER", "EVALUATOR", "AUDITOR"});

    auto members = infrastructure::Database::client().execSqlSync(
        std::string("SELECT m.id::text AS id, m.username, m.display_name, "
                    "       m.status, m.is_system, m.mfa_enabled, ") +
            web::sqlUtc("m.created_at") +
            " AS created_at "
            "FROM members m "
            "WHERE m.organization_id = $1 AND m.is_system = false "
            "ORDER BY lower(m.username)",
        context.member.organizationId);

    auto roleRows = infrastructure::Database::client().execSqlSync(
        "SELECT mr.member_id::text AS member_id, mr.role_code "
        "FROM member_roles mr "
        "JOIN members m ON m.id = mr.member_id "
        "WHERE m.organization_id = $1 "
        "ORDER BY mr.role_code",
        context.member.organizationId);

    std::map<std::string, std::vector<std::string>> rolesByMember;
    for (const auto& row : roleRows)
    {
        rolesByMember[row["member_id"].as<std::string>()].push_back(
            row["role_code"].as<std::string>());
    }

    Json::Value items(Json::arrayValue);
    for (const auto& row : members)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["username"] = row["username"].as<std::string>();
        item["display_name"] = row["display_name"].as<std::string>();
        item["status"] = row["status"].as<std::string>();
        item["is_system"] = row["is_system"].as<bool>();
        item["mfa_enabled"] = row["mfa_enabled"].as<bool>();
        item["created_at"] = row["created_at"].as<std::string>();

        Json::Value roles(Json::arrayValue);
        auto found =
            rolesByMember.find(item["id"].as<std::string>());
        if (found != rolesByMember.end())
        {
            for (const auto& role : found->second)
                roles.append(role);
        }
        item["roles"] = roles;
        items.append(item);
    }

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value AdminService::createMember(const AuthContext& context,
                                       const Json::Value& body)
{
    web::requireRole(context, "ADMIN");

    std::string username = lowerCopy(web::requireString(body, "username", 40));
    if (!std::regex_match(username, kUsernamePattern))
        throw web::ApiError(
            422,
            "INVALID_USERNAME",
            "Username must be 3-40 characters using a-z, 0-9, _, . or -");
    const std::string displayName =
        web::requireString(body, "display_name", 200);
    const std::string password = web::requireString(body, "password", 200);
    if (password.size() < 12)
        throw web::ApiError(422, "WEAK_PASSWORD",
                            "The password must be at least 12 characters");

    if (!body.isMember("roles") || !body["roles"].isArray())
        throw web::ApiError(400, "INVALID_FIELD", "roles must be an array");

    std::set<std::string> roles;
    roles.insert("MEMBER");
    for (const auto& value : body["roles"])
    {
        if (!value.isString())
            throw web::ApiError(400, "INVALID_FIELD",
                                "roles must contain strings");
        const std::string role = upperCopy(value.asString());
        if (assignableRoles().count(role) == 0)
            throw web::ApiError(422, "INVALID_ROLE",
                                "Unknown role: " + role);
        roles.insert(role);
    }

    const std::string passwordHash = infrastructure::hashPassword(password);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = transaction.execSqlSync(
                std::string(
                    "INSERT INTO members "
                    "(organization_id, username, display_name, password_hash, "
                    " status, is_system) "
                    "VALUES ($1, $2, $3, $4, 'ACTIVE', false) "
                    "ON CONFLICT DO NOTHING RETURNING id::text, ") +
                    web::sqlUtc("created_at") + " AS created_at",
                context.member.organizationId,
                username,
                displayName,
                passwordHash);
            if (inserted.empty())
                throw web::ApiError(409, "USERNAME_TAKEN",
                                    "That username is already in use");

            const std::string memberId = inserted[0]["id"].as<std::string>();

            for (const auto& role : roles)
            {
                transaction.execSqlSync(
                    "INSERT INTO member_roles "
                    "(member_id, role_code, granted_by) "
                    "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING",
                    memberId,
                    role,
                    context.member.id);
            }

            transaction.execSqlSync(
                "INSERT INTO wallets (organization_id, owner_member_id, kind) "
                "VALUES ($1, $2, 'MEMBER')",
                context.member.organizationId,
                memberId);
            XpService::grantGenesisIfNeeded(transaction,
                                            context.member.organizationId,
                                            memberId,
                                            context.member.id);

            Json::Value payload;
            payload["username"] = username;
            Json::Value roleList(Json::arrayValue);
            for (const auto& role : roles)
                roleList.append(role);
            payload["roles"] = roleList;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "MEMBER_CREATED",
                                             "member",
                                             memberId,
                                             payload);

            Json::Value member;
            member["id"] = memberId;
            member["username"] = username;
            member["display_name"] = displayName;
            member["status"] = "ACTIVE";
            member["is_system"] = false;
            member["mfa_enabled"] = false;
            member["created_at"] =
                inserted[0]["created_at"].as<std::string>();
            member["roles"] = roleList;
            return member;
        });
}

Json::Value AdminService::listDisclosures()
{
    const std::string organizationId = publicOrganizationId();
    auto rows = infrastructure::Database::client().execSqlSync(
        std::string("SELECT d.id::text AS id, d.version, d.title, d.body, ") +
        web::sqlUtc("d.effective_at") + " AS effective_at, " +
        web::sqlUtc("d.created_at") +
        " AS created_at "
        "FROM disclosures d "
        "WHERE d.organization_id = $1 "
        "ORDER BY d.created_at DESC, d.id DESC",
        organizationId);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["version"] = static_cast<Json::Int64>(row["version"].as<int>());
        item["title"] = row["title"].as<std::string>();
        item["body"] = row["body"].as<std::string>();
        item["effective_at"] = row["effective_at"].as<std::string>();
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value AdminService::publishDisclosure(const AuthContext& context,
                                            const Json::Value& body)
{
    web::requireRole(context, "ADMIN");

    const std::string title = web::requireString(body, "title", 200);
    const std::string text = web::requireString(body, "body", 20000);
    const std::string effectiveAt =
        web::optionalString(body, "effective_at", "");
    if (!effectiveAt.empty() &&
        !std::regex_match(effectiveAt, kIsoTimestampPattern))
        throw web::ApiError(400, "INVALID_FIELD",
                            "effective_at must be an ISO-8601 timestamp");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto organization = transaction.execSqlSync(
                "SELECT id FROM organizations WHERE id = $1 FOR UPDATE",
                context.member.organizationId);
            if (organization.empty())
                throw std::runtime_error("organisation not found");

            auto versions = transaction.execSqlSync(
                "SELECT COALESCE(MAX(version), 0) + 1 AS version "
                "FROM disclosures WHERE organization_id = $1",
                context.member.organizationId);
            const int version = versions[0]["version"].as<int>();

            auto inserted = transaction.execSqlSync(
                std::string(
                    "INSERT INTO disclosures "
                    "(organization_id, version, title, body, effective_at, "
                    " created_by) "
                    "VALUES ($1, $2, $3, $4, "
                    "        CASE WHEN $5::text = '' THEN now() "
                    "        ELSE $5::text::timestamptz END, $6) "
                    "RETURNING id::text, ") +
                    web::sqlUtc("effective_at") + " AS effective_at, " +
                    web::sqlUtc("created_at") + " AS created_at",
                context.member.organizationId,
                version,
                title,
                text,
                effectiveAt,
                context.member.id);
            if (inserted.empty())
                throw std::runtime_error("disclosure insert failed");

            const std::string disclosureId =
                inserted[0]["id"].as<std::string>();

            Json::Value payload;
            payload["version"] = static_cast<Json::Int64>(version);
            payload["title"] = title;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "DISCLOSURE_PUBLISHED",
                                             "disclosure",
                                             disclosureId,
                                             payload);

            Json::Value item;
            item["id"] = disclosureId;
            item["version"] = static_cast<Json::Int64>(version);
            item["title"] = title;
            item["body"] = text;
            item["effective_at"] =
                inserted[0]["effective_at"].as<std::string>();
            item["created_at"] =
                inserted[0]["created_at"].as<std::string>();
            return item;
        });
}

Json::Value AdminService::fileComplaint(const AuthContext& context,
                                        const Json::Value& body)
{
    const std::string subject = web::requireString(body, "subject", 200);
    const std::string text = web::requireString(body, "body", 20000);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = transaction.execSqlSync(
                std::string(
                    "INSERT INTO complaints "
                    "(organization_id, member_id, subject, body) "
                    "VALUES ($1, $2, $3, $4) "
                    "RETURNING id::text, ") +
                    web::sqlUtc("created_at") + " AS created_at",
                context.member.organizationId,
                context.member.id,
                subject,
                text);
            if (inserted.empty())
                throw std::runtime_error("complaint insert failed");

            const std::string complaintId =
                inserted[0]["id"].as<std::string>();

            Json::Value payload;
            payload["subject"] = subject;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "COMPLAINT_FILED",
                                             "complaint",
                                             complaintId,
                                             payload);

            Json::Value item;
            item["id"] = complaintId;
            item["member_id"] = context.member.id;
            item["member_username"] = context.member.username;
            item["subject"] = subject;
            item["body"] = text;
            item["status"] = "OPEN";
            item["resolution"] = "";
            item["resolved_by"] = Json::Value::null;
            item["resolved_by_username"] = Json::Value::null;
            item["created_at"] =
                inserted[0]["created_at"].as<std::string>();
            item["resolved_at"] = Json::Value::null;
            return item;
        });
}

Json::Value AdminService::listComplaints(const AuthContext& context,
                                         int limit,
                                         int offset)
{
    web::requireAnyRole(context, {"ADMIN", "EVALUATOR", "AUDITOR"});

    auto rows = infrastructure::Database::client().execSqlSync(
        complaintSelectSql() + "WHERE c.organization_id = $1 "
        "ORDER BY c.created_at DESC, c.id DESC LIMIT $2::int OFFSET $3::int",
        context.member.organizationId,
        limit,
        offset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(complaintJson(row));

    Json::Value result;
    result["items"] = items;
    result["limit"] = static_cast<Json::Int64>(limit);
    result["offset"] = static_cast<Json::Int64>(offset);
    auto totals = infrastructure::Database::client().execSqlSync(
        "SELECT COUNT(*) AS total FROM complaints WHERE organization_id = $1",
        context.member.organizationId);
    result["total"] = static_cast<Json::Int64>(
        totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    return result;
}

Json::Value AdminService::resolveComplaint(const AuthContext& context,
                                           const std::string& complaintId,
                                           const Json::Value& body)
{
    web::requireRole(context, "ADMIN");

    if (!looksLikeId(complaintId))
        throw web::ApiError(404, "COMPLAINT_NOT_FOUND", "Complaint not found");

    const std::string resolution =
        web::requireString(body, "resolution", 20000);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = transaction.execSqlSync(
                "SELECT status FROM complaints "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                complaintId,
                context.member.organizationId);
            if (existing.empty())
                throw web::ApiError(404, "COMPLAINT_NOT_FOUND",
                                    "Complaint not found");
            if (existing[0]["status"].as<std::string>() == "RESOLVED")
                throw web::ApiError(409, "COMPLAINT_ALREADY_RESOLVED",
                                    "The complaint is already resolved");

            transaction.execSqlSync(
                "UPDATE complaints SET status = 'RESOLVED', resolution = $3, "
                "resolved_by = $4, resolved_at = now() "
                "WHERE id = $1 AND organization_id = $2",
                complaintId,
                context.member.organizationId,
                resolution,
                context.member.id);

            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "COMPLAINT_RESOLVED",
                                             "complaint",
                                             complaintId,
                                             Json::Value(Json::objectValue));

            auto rows = transaction.execSqlSync(
                complaintSelectSql() +
                    "WHERE c.id = $1 AND c.organization_id = $2",
                complaintId,
                context.member.organizationId);
            if (rows.empty())
                throw std::runtime_error("complaint not found after update");
            return complaintJson(rows[0]);
        });
}

Json::Value AdminService::updateMemberState(const AuthContext& context,
                                            const std::string& memberId,
                                            const std::string& action,
                                            const Json::Value& body)
{
    web::requireRole(context, "ADMIN");
    if (!looksLikeId(memberId))
        throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
    if (action != "SUSPEND" && action != "REACTIVATE" &&
        action != "REVOKE_SESSIONS" && action != "ANONYMIZE")
        throw web::ApiError(400, "INVALID_FIELD", "Unknown member action");
    if (action == "ANONYMIZE")
    {
        const std::string confirmation =
            web::requireString(body, "confirmation", 20);
        if (confirmation != "ANONYMIZE")
            throw web::ApiError(400, "INVALID_FIELD",
                                "confirmation must be ANONYMIZE");
    }
    if (memberId == context.member.id)
        throw web::ApiError(409, "SELF_ACTION_FORBIDDEN",
                            "You cannot perform this action on your own account");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto members = transaction.execSqlSync(
                "SELECT id::text AS id, username, display_name, status, "
                "       is_system FROM members "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                memberId,
                context.member.organizationId);
            if (members.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            if (members[0]["is_system"].as<bool>())
                throw web::ApiError(409, "SYSTEM_MEMBER",
                                    "System members cannot be changed here");

            std::string eventType;
            if (action == "SUSPEND")
            {
                transaction.execSqlSync(
                    "UPDATE members SET status = 'SUSPENDED' WHERE id = $1",
                    memberId);
                transaction.execSqlSync(
                    "DELETE FROM sessions WHERE member_id = $1", memberId);
                eventType = "MEMBER_SUSPENDED";
            }
            else if (action == "REACTIVATE")
            {
                transaction.execSqlSync(
                    "UPDATE members SET status = 'ACTIVE' WHERE id = $1",
                    memberId);
                eventType = "MEMBER_REACTIVATED";
            }
            else if (action == "REVOKE_SESSIONS")
            {
                transaction.execSqlSync(
                    "DELETE FROM sessions WHERE member_id = $1", memberId);
                eventType = "MEMBER_SESSIONS_REVOKED";
            }
            else
            {
                transaction.execSqlSync(
                    "UPDATE members SET "
                    "username = 'deleted-' || substr(id::text, 1, 8), "
                    "display_name = 'Deleted member', password_hash = '', "
                    "status = 'SUSPENDED', mfa_enabled = false, "
                    "mfa_secret = NULL, last_totp_step = 0 "
                    "WHERE id = $1",
                    memberId);
                transaction.execSqlSync(
                    "DELETE FROM sessions WHERE member_id = $1", memberId);
                eventType = "MEMBER_ANONYMIZED";
            }

            Json::Value payload;
            payload["target_member_id"] = memberId;
            payload["action"] = action;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             eventType,
                                             "member",
                                             memberId,
                                             payload);

            auto updated = transaction.execSqlSync(
                "SELECT id::text AS id, username, display_name, status, "
                "       is_system, mfa_enabled, " +
                    web::sqlUtc("created_at") +
                    " AS created_at FROM members WHERE id = $1",
                memberId);
            Json::Value result;
            result["id"] = updated[0]["id"].as<std::string>();
            result["username"] = updated[0]["username"].as<std::string>();
            result["display_name"] =
                updated[0]["display_name"].as<std::string>();
            result["status"] = updated[0]["status"].as<std::string>();
            result["is_system"] = updated[0]["is_system"].as<bool>();
            result["mfa_enabled"] = updated[0]["mfa_enabled"].as<bool>();
            result["created_at"] =
                updated[0]["created_at"].as<std::string>();
            return result;
        });
}

}  // namespace dcms::application
