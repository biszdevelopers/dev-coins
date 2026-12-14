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
#include "infrastructure/database/repositories/AdminServiceRepository.h"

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


// Public endpoints have no session. They serve the configured public
// organisation, or the only organisation when exactly one exists.
std::string publicOrganizationId()
{
    const char* configured = std::getenv("DCMS_PUBLIC_ORG_SLUG");
    if (configured != nullptr && *configured != '\0')
    {
        auto rows = infrastructure::repositories::AdminServiceRepository::selectOrganizations(infrastructure::Database::client(), std::string(configured));
        if (rows.empty())
            throw web::ApiError(404, "ORGANIZATION_NOT_FOUND",
                                "Public organisation is not configured");
        return rows[0]["id"].as<std::string>();
    }

    auto rows = infrastructure::repositories::AdminServiceRepository::selectOrganizations2(infrastructure::Database::client());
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

    auto members = infrastructure::repositories::AdminServiceRepository::selectMembers(infrastructure::Database::client(), context.member.organizationId);

    auto roleRows = infrastructure::repositories::AdminServiceRepository::selectMemberRoles(infrastructure::Database::client(), context.member.organizationId);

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
            auto inserted = infrastructure::repositories::AdminServiceRepository::insertMembers(transaction, context.member.organizationId, username, displayName, passwordHash);
            if (inserted.empty())
                throw web::ApiError(409, "USERNAME_TAKEN",
                                    "That username is already in use");

            const std::string memberId = inserted[0]["id"].as<std::string>();

            for (const auto& role : roles)
            {
                infrastructure::repositories::AdminServiceRepository::insertMemberRoles(transaction, memberId, role, context.member.id);
            }

            infrastructure::repositories::AdminServiceRepository::insertWallets(transaction, context.member.organizationId, memberId);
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
    auto rows = infrastructure::repositories::AdminServiceRepository::selectDisclosures(infrastructure::Database::client(), organizationId);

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
            auto organization = infrastructure::repositories::AdminServiceRepository::selectOrganizations3(transaction, context.member.organizationId);
            if (organization.empty())
                throw std::runtime_error("organisation not found");

            auto versions = infrastructure::repositories::AdminServiceRepository::selectDisclosures2(transaction, context.member.organizationId);
            const int version = versions[0]["version"].as<int>();

            auto inserted = infrastructure::repositories::AdminServiceRepository::insertDisclosures(transaction, context.member.organizationId, version, title, text, effectiveAt, context.member.id);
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
            auto inserted = infrastructure::repositories::AdminServiceRepository::insertComplaints(transaction, context.member.organizationId, context.member.id, subject, text);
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

    auto rows = infrastructure::repositories::AdminServiceRepository::query13(infrastructure::Database::client(), context.member.organizationId, limit, offset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(complaintJson(row));

    Json::Value result;
    result["items"] = items;
    result["limit"] = static_cast<Json::Int64>(limit);
    result["offset"] = static_cast<Json::Int64>(offset);
    auto totals = infrastructure::repositories::AdminServiceRepository::selectComplaints(infrastructure::Database::client(), context.member.organizationId);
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
            auto existing = infrastructure::repositories::AdminServiceRepository::selectComplaints2(transaction, complaintId, context.member.organizationId);
            if (existing.empty())
                throw web::ApiError(404, "COMPLAINT_NOT_FOUND",
                                    "Complaint not found");
            if (existing[0]["status"].as<std::string>() == "RESOLVED")
                throw web::ApiError(409, "COMPLAINT_ALREADY_RESOLVED",
                                    "The complaint is already resolved");

            infrastructure::repositories::AdminServiceRepository::updateComplaints(transaction, complaintId, context.member.organizationId, resolution, context.member.id);

            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "COMPLAINT_RESOLVED",
                                             "complaint",
                                             complaintId,
                                             Json::Value(Json::objectValue));

            auto rows = infrastructure::repositories::AdminServiceRepository::query17(transaction, complaintId, context.member.organizationId);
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
            auto members = infrastructure::repositories::AdminServiceRepository::selectMembers2(transaction, memberId, context.member.organizationId);
            if (members.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            if (members[0]["is_system"].as<bool>())
                throw web::ApiError(409, "SYSTEM_MEMBER",
                                    "System members cannot be changed here");

            std::string eventType;
            if (action == "SUSPEND")
            {
                infrastructure::repositories::AdminServiceRepository::updateMembers(transaction, memberId);
                infrastructure::repositories::AdminServiceRepository::deleteSessions(transaction, memberId);
                eventType = "MEMBER_SUSPENDED";
            }
            else if (action == "REACTIVATE")
            {
                infrastructure::repositories::AdminServiceRepository::updateMembers2(transaction, memberId);
                eventType = "MEMBER_REACTIVATED";
            }
            else if (action == "REVOKE_SESSIONS")
            {
                infrastructure::repositories::AdminServiceRepository::deleteSessions2(transaction, memberId);
                eventType = "MEMBER_SESSIONS_REVOKED";
            }
            else
            {
                infrastructure::repositories::AdminServiceRepository::updateMembers3(transaction, memberId);
                infrastructure::repositories::AdminServiceRepository::deleteSessions3(transaction, memberId);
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

            auto updated = infrastructure::repositories::AdminServiceRepository::selectMembers3(transaction, memberId);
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
