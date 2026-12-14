#include "infrastructure/database/MemberAdmin.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "application/xp/XpService.h"

namespace dcms::infrastructure
{
namespace
{

struct OrganizationInfo
{
    std::string id;
    std::string slug;
    bool created{false};
};

std::string one(const drogon::orm::Result& result, const std::string& column,
                const std::string& context)
{
    if (result.empty())
        throw std::runtime_error("member admin: missing result for " + context);
    return result[0][column].as<std::string>();
}

std::string env(const char* name, const std::string& fallback)
{
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? std::string(value) : fallback;
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

bool validSlug(const std::string& slug)
{
    if (slug.size() < 3 || slug.size() > 40)
        return false;
    return std::all_of(slug.begin(), slug.end(), [](unsigned char c)
                       { return std::islower(c) || std::isdigit(c) || c == '-'; });
}

bool validUsername(const std::string& username)
{
    if (username.size() < 3 || username.size() > 40)
        return false;
    return std::all_of(
        username.begin(), username.end(), [](unsigned char c)
        { return std::islower(c) || std::isdigit(c) || c == '_' || c == '.' || c == '-'; });
}

void requirePassword(const std::string& password)
{
    if (password.size() < 12)
        throw std::runtime_error("password must be at least 12 characters");
}

OrganizationInfo resolveOrganization(infrastructure::Transaction& transaction, bool createIfMissing)
{
    const std::string configuredSlug = env("DCMS_PUBLIC_ORG_SLUG", "");
    auto organizations = transaction.execSqlSync("SELECT id::text AS id, slug FROM organizations "
                                                 "ORDER BY created_at ASC");

    if (organizations.empty())
    {
        if (!createIfMissing)
            throw std::runtime_error("no organisation exists; create the first admin first");
        const std::string slug = configuredSlug.empty() ? "dcms" : configuredSlug;
        if (!validSlug(slug))
            throw std::runtime_error(
                "organisation slug must be 3-40 lowercase letters, digits or '-'");
        const std::string name = env("DCMS_ORGANIZATION_NAME", slug == "dcms" ? "DCMS" : slug);
        auto inserted =
            transaction.execSqlSync("INSERT INTO organizations (slug, name, deployment_profile) "
                                    "VALUES ($1, $2, 'LIVE') RETURNING id::text",
                                    slug, name);
        return {one(inserted, "id", "organisation"), slug, true};
    }

    if (organizations.size() == 1)
        return {organizations[0]["id"].as<std::string>(),
                organizations[0]["slug"].as<std::string>(), false};

    if (configuredSlug.empty())
        throw std::runtime_error("multiple organisations exist; set DCMS_PUBLIC_ORG_SLUG");
    for (const auto& row : organizations)
    {
        if (row["slug"].as<std::string>() == configuredSlug)
            return {row["id"].as<std::string>(), configuredSlug, false};
    }
    throw std::runtime_error("DCMS_PUBLIC_ORG_SLUG does not match an organisation");
}

std::set<std::string> knownRoles(infrastructure::Transaction& transaction)
{
    std::set<std::string> roles;
    auto rows = transaction.execSqlSync("SELECT code FROM roles");
    for (const auto& row : rows)
        roles.insert(row["code"].as<std::string>());
    if (roles.empty())
        throw std::runtime_error("no roles exist; run migrations first");
    return roles;
}

std::set<std::string> normalizeRoles(infrastructure::Transaction& transaction,
                                     const std::vector<std::string>& rawRoles)
{
    if (rawRoles.empty())
        throw std::runtime_error("at least one role is required");
    const auto allowed = knownRoles(transaction);
    std::set<std::string> roles;
    for (const auto& rawRole : rawRoles)
    {
        const std::string role = upperCopy(rawRole);
        if (allowed.count(role) == 0)
            throw std::runtime_error("unknown role: " + role);
        roles.insert(role);
    }
    return roles;
}

std::vector<std::string> rolesOf(infrastructure::Transaction& transaction, const std::string& memberId)
{
    auto rows = transaction.execSqlSync("SELECT role_code FROM member_roles WHERE member_id = $1 "
                                        "ORDER BY role_code",
                                        memberId);
    std::vector<std::string> roles;
    roles.reserve(rows.size());
    for (const auto& row : rows)
        roles.push_back(row["role_code"].as<std::string>());
    return roles;
}

Json::Value rolesJson(const std::vector<std::string>& roles)
{
    Json::Value value(Json::arrayValue);
    for (const auto& role : roles)
        value.append(role);
    return value;
}

drogon::orm::Row findMember(infrastructure::Transaction& transaction,
                            const OrganizationInfo& organization, const std::string& username)
{
    auto rows =
        transaction.execSqlSync("SELECT id::text AS id, username, display_name, status, is_system "
                                "FROM members WHERE organization_id = $1 AND lower(username) = $2",
                                organization.id, lowerCopy(username));
    if (rows.empty())
        throw std::runtime_error("member not found: " + username);
    if (rows[0]["is_system"].as<bool>())
        throw std::runtime_error("system members cannot be changed");
    return rows[0];
}

long long otherActiveAdmins(infrastructure::Transaction& transaction,
                            const std::string& organizationId, const std::string& memberId)
{
    auto rows = transaction.execSqlSync("SELECT COUNT(*) AS total FROM members m "
                                        "JOIN member_roles r ON r.member_id = m.id "
                                        "WHERE m.organization_id = $1 AND r.role_code = 'ADMIN' "
                                        "  AND m.status = 'ACTIVE' AND m.id <> $2",
                                        organizationId, memberId);
    return rows.empty() ? 0 : rows[0]["total"].as<long long>();
}

Json::Value memberJson(infrastructure::Transaction& transaction, const std::string& memberId)
{
    auto rows =
        transaction.execSqlSync("SELECT id::text AS id, username, display_name, status, is_system, "
                                "       mfa_enabled, created_at::text AS created_at "
                                "FROM members WHERE id = $1",
                                memberId);
    if (rows.empty())
        throw std::runtime_error("member disappeared after update");
    const auto& row = rows[0];
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["display_name"] = row["display_name"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["is_system"] = row["is_system"].as<bool>();
    item["mfa_enabled"] = row["mfa_enabled"].as<bool>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["roles"] = rolesJson(rolesOf(transaction, memberId));
    return item;
}

void ensureFoundation(infrastructure::Transaction& transaction, const OrganizationInfo& organization)
{
    transaction.execSqlSync("INSERT INTO organization_settings "
                            "(organization_id, procurement_budget_usd_cents, "
                            " opening_reference_usd_cents_per_dc, opening_reference_evidence) "
                            "VALUES ($1, 50000, 100, "
                            " 'Opening reference pending a verified index. "
                            "Not a redemption promise.') ON CONFLICT DO NOTHING",
                            organization.id);

    transaction.execSqlSync("INSERT INTO members "
                            "(organization_id, username, display_name, password_hash, status, "
                            " is_system) VALUES ($1, '__treasury__', 'Club Treasury', '', "
                            " 'SYSTEM', true) ON CONFLICT (organization_id, username) DO NOTHING",
                            organization.id);
    auto treasury =
        transaction.execSqlSync("SELECT id::text AS id FROM members "
                                "WHERE organization_id = $1 AND username = '__treasury__'",
                                organization.id);
    const std::string treasuryId = one(treasury, "id", "treasury member");
    transaction.execSqlSync("INSERT INTO member_roles (member_id, role_code) "
                            "VALUES ($1, 'MEMBER') ON CONFLICT DO NOTHING",
                            treasuryId);
    for (const char* kind : {"TREASURY", "ESCROW", "ISSUANCE_CONTROL", "RETIREMENT_CONTROL"})
    {
        transaction.execSqlSync("INSERT INTO wallets (organization_id, owner_member_id, kind) "
                                "VALUES ($1, NULL, $2) ON CONFLICT DO NOTHING",
                                organization.id, std::string(kind));
    }
}

void audit(infrastructure::Transaction& transaction, const std::string& organizationId,
           const std::string& eventType, const std::string& memberId, const Json::Value& payload)
{
    appendAuditEvent(transaction, organizationId, "", eventType, "member", memberId, payload);
}

} // namespace

Json::Value createMember(const Config& config, const std::string& rawUsername,
                         const std::string& displayName, const std::vector<std::string>& rawRoles,
                         const std::string& password)
{
    const std::string username = lowerCopy(rawUsername);
    if (!validUsername(username))
        throw std::runtime_error("username must be 3-40 characters using a-z, 0-9, _, . or -");
    if (displayName.empty() || displayName.size() > 200)
        throw std::runtime_error("display name must be 1-200 characters");
    requirePassword(password);

    Database::initialize(config);

    return inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value
        {
            const auto organization = resolveOrganization(transaction, true);
            ensureFoundation(transaction, organization);
            const auto roles = normalizeRoles(transaction, rawRoles);

            auto inserted = transaction.execSqlSync(
                "INSERT INTO members "
                "(organization_id, username, display_name, password_hash, status, "
                " is_system) VALUES ($1, $2, $3, $4, 'ACTIVE', false) "
                "ON CONFLICT DO NOTHING RETURNING id::text",
                organization.id, username, displayName, hashPassword(password));
            if (inserted.empty())
                throw std::runtime_error("username already exists in this organisation");
            const std::string memberId = one(inserted, "id", "member");

            for (const auto& role : roles)
            {
                transaction.execSqlSync("INSERT INTO member_roles (member_id, role_code) "
                                        "VALUES ($1, $2)",
                                        memberId, role);
            }
            transaction.execSqlSync("INSERT INTO wallets (organization_id, owner_member_id, kind) "
                                    "VALUES ($1, $2, 'MEMBER')",
                                    organization.id, memberId);
            application::XpService::grantGenesisIfNeeded(
                transaction, organization.id, memberId, "");

            Json::Value payload;
            payload["username"] = username;
            payload["roles"] = rolesJson(std::vector<std::string>(roles.begin(), roles.end()));
            payload["source"] = "offline-cli";
            audit(transaction, organization.id, "MEMBER_CREATED", memberId, payload);

            Json::Value summary = memberJson(transaction, memberId);
            summary["organization_slug"] = organization.slug;
            summary["organization_created"] = organization.created;
            return summary;
        });
}

Json::Value listMembers(const Config& config)
{
    Database::initialize(config);

    return inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value
        {
            const auto organization = resolveOrganization(transaction, false);
            auto members = transaction.execSqlSync(
                "SELECT id::text AS id, username, display_name, status, is_system, "
                "       mfa_enabled, created_at::text AS created_at "
                "FROM members WHERE organization_id = $1 "
                "ORDER BY is_system ASC, lower(username) ASC",
                organization.id);
            auto roleRows =
                transaction.execSqlSync("SELECT r.member_id::text AS member_id, r.role_code "
                                        "FROM member_roles r "
                                        "JOIN members m ON m.id = r.member_id "
                                        "WHERE m.organization_id = $1 ORDER BY r.role_code",
                                        organization.id);
            std::map<std::string, std::vector<std::string>> rolesByMember;
            for (const auto& row : roleRows)
                rolesByMember[row["member_id"].as<std::string>()].push_back(
                    row["role_code"].as<std::string>());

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
                const auto found = rolesByMember.find(item["id"].as<std::string>());
                item["roles"] = rolesJson(found == rolesByMember.end() ? std::vector<std::string>{}
                                                                       : found->second);
                items.append(item);
            }

            Json::Value result;
            result["organization_slug"] = organization.slug;
            result["items"] = items;
            return result;
        });
}

Json::Value setMemberStatus(const Config& config, const std::string& username,
                            const std::string& rawStatus)
{
    const std::string status = upperCopy(rawStatus);
    if (status != "ACTIVE" && status != "SUSPENDED")
        throw std::runtime_error("status must be ACTIVE or SUSPENDED");

    Database::initialize(config);

    return inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value
        {
            const auto organization = resolveOrganization(transaction, false);
            const auto member = findMember(transaction, organization, username);
            const std::string memberId = member["id"].as<std::string>();
            const std::string current = member["status"].as<std::string>();

            if (current == status)
            {
                Json::Value unchanged = memberJson(transaction, memberId);
                unchanged["changed"] = false;
                return unchanged;
            }

            const auto roles = rolesOf(transaction, memberId);
            const bool isAdmin = std::find(roles.begin(), roles.end(), "ADMIN") != roles.end();
            if (status == "SUSPENDED" && isAdmin &&
                otherActiveAdmins(transaction, organization.id, memberId) == 0)
                throw std::runtime_error("cannot suspend the last active administrator");

            transaction.execSqlSync("UPDATE members SET status = $2 WHERE id = $1", memberId,
                                    status);
            if (status == "SUSPENDED")
                transaction.execSqlSync("DELETE FROM sessions WHERE member_id = $1", memberId);

            Json::Value payload;
            payload["username"] = member["username"].as<std::string>();
            payload["from"] = current;
            payload["to"] = status;
            payload["source"] = "offline-cli";
            audit(transaction, organization.id, "MEMBER_STATUS_CHANGED", memberId, payload);

            Json::Value result = memberJson(transaction, memberId);
            result["changed"] = true;
            return result;
        });
}

Json::Value setMemberRoles(const Config& config, const std::string& username,
                           const std::vector<std::string>& rawRoles)
{
    Database::initialize(config);

    return inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value
        {
            const auto organization = resolveOrganization(transaction, false);
            const auto member = findMember(transaction, organization, username);
            const std::string memberId = member["id"].as<std::string>();
            const auto roles = normalizeRoles(transaction, rawRoles);
            const auto before = rolesOf(transaction, memberId);

            if (std::set<std::string>(before.begin(), before.end()) == roles)
            {
                Json::Value unchanged = memberJson(transaction, memberId);
                unchanged["changed"] = false;
                return unchanged;
            }

            const bool wasAdmin = std::find(before.begin(), before.end(), "ADMIN") != before.end();
            if (wasAdmin && roles.count("ADMIN") == 0 &&
                otherActiveAdmins(transaction, organization.id, memberId) == 0)
                throw std::runtime_error("cannot remove ADMIN from the last active administrator");

            transaction.execSqlSync("DELETE FROM member_roles WHERE member_id = $1", memberId);
            for (const auto& role : roles)
            {
                transaction.execSqlSync("INSERT INTO member_roles (member_id, role_code) "
                                        "VALUES ($1, $2)",
                                        memberId, role);
            }

            Json::Value payload;
            payload["username"] = member["username"].as<std::string>();
            payload["before"] = rolesJson(before);
            payload["after"] = rolesJson(std::vector<std::string>(roles.begin(), roles.end()));
            payload["source"] = "offline-cli";
            audit(transaction, organization.id, "MEMBER_ROLES_CHANGED", memberId, payload);

            Json::Value result = memberJson(transaction, memberId);
            result["changed"] = true;
            return result;
        });
}

Json::Value resetMemberPassword(const Config& config, const std::string& username,
                                const std::string& password)
{
    requirePassword(password);
    Database::initialize(config);

    return inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value
        {
            const auto organization = resolveOrganization(transaction, false);
            const auto member = findMember(transaction, organization, username);
            const std::string memberId = member["id"].as<std::string>();

            transaction.execSqlSync("UPDATE members SET password_hash = $2 WHERE id = $1", memberId,
                                    hashPassword(password));
            transaction.execSqlSync("DELETE FROM sessions WHERE member_id = $1", memberId);

            Json::Value payload;
            payload["username"] = member["username"].as<std::string>();
            payload["sessions_revoked"] = true;
            payload["source"] = "offline-cli";
            audit(transaction, organization.id, "MEMBER_PASSWORD_RESET", memberId, payload);

            Json::Value result;
            result["username"] = member["username"].as<std::string>();
            result["password_changed"] = true;
            result["sessions_revoked"] = true;
            return result;
        });
}

} // namespace dcms::infrastructure
