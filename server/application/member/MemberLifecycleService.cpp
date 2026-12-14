#include "application/member/MemberLifecycleService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kUsernamePattern(R"(^[a-z0-9_.-]{3,40}$)");
const std::regex kTokenPattern(R"(^[0-9a-f]{64}$)");
const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");

const std::set<std::string>& assignableRoles()
{
    static const std::set<std::string> roles = {
        "MARKET_ADMIN", "BOUNTY_REVIEWER", "AUDITOR", "MEMBER"};
    return roles;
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

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    builder["commentStyle"] = "None";
    return Json::writeString(builder, value);
}

Json::Value parseJsonArray(const std::string& text)
{
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors) ||
        !value.isArray())
        return Json::Value(Json::arrayValue);
    return value;
}

std::string validationError(const std::string& username,
                            const std::string& displayName,
                            const std::string& password)
{
    if (!std::regex_match(username, kUsernamePattern))
        return "Username must be 3-40 characters using a-z, 0-9, _, . or -";
    if (displayName.empty() || displayName.size() > 200)
        return "Display name must be 1-200 characters";
    if (password.size() < 12 || password.size() > 200)
        return "The password must be 12-200 characters";
    return "";
}

std::string invitationStatus(const drogon::orm::Row& row)
{
    if (!row["revoked_at"].isNull())
        return "REVOKED";
    if (!row["used_at"].isNull())
        return "USED";
    if (row["is_expired"].as<bool>())
        return "EXPIRED";
    return "ACTIVE";
}

Json::Value invitationJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["roles"] = parseJsonArray(row["roles"].as<std::string>());
    item["status"] = invitationStatus(row);
    item["created_by"] = row["created_by_username"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["expires_at"] = row["expires_at"].as<std::string>();
    item["used_at"] =
        row["used_at"].isNull() ? Json::Value::null : Json::Value(row["used_at"].as<std::string>());
    item["used_member_id"] = row["used_member_id"].isNull()
                                 ? Json::Value::null
                                 : Json::Value(row["used_member_id"].as<std::string>());
    return item;
}

}  // namespace

Json::Value MemberLifecycleService::listInvitations(const AuthContext& context)
{
    web::requireRole(context, "ADMIN");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT i.id::text AS id, i.roles::text AS roles, i.created_at, "
                "       i.expires_at, i.used_at, i.used_member_id::text AS used_member_id, "
                "       i.revoked_at, (i.expires_at <= now()) AS is_expired, "
                "       creator.username AS created_by_username "
                "FROM member_invitations i "
                "JOIN members creator ON creator.id = i.created_by "
                "WHERE i.organization_id = $1 "
                "ORDER BY i.created_at DESC LIMIT 100",
                context.member.organizationId);

            Json::Value items(Json::arrayValue);
            for (const auto& row : rows)
                items.append(invitationJson(row));

            Json::Value result;
            result["items"] = items;
            return result;
        });
}

Json::Value MemberLifecycleService::createInvitation(const AuthContext& context,
                                                     const Json::Value& body)
{
    web::requireRole(context, "ADMIN");

    std::set<std::string> roles{"MEMBER"};
    if (body.isMember("roles"))
    {
        if (!body["roles"].isArray())
            throw web::ApiError(400, "INVALID_FIELD", "roles must be an array");
        for (const auto& value : body["roles"])
        {
            if (!value.isString())
                throw web::ApiError(400, "INVALID_FIELD", "roles must contain strings");
            const std::string role = upperCopy(value.asString());
            if (assignableRoles().count(role) == 0)
                throw web::ApiError(422, "INVALID_ROLE", "Unknown role: " + role);
            roles.insert(role);
        }
    }

    const bool privileged = roles.size() > 1 || roles.count("MEMBER") == 0;
    if (privileged)
        web::requireVerifiedMfa(context);

    const std::int64_t hours =
        web::optionalInt64(body, "expires_in_hours", 168);
    if (hours < 1 || hours > 720)
        throw web::ApiError(422,
                            "INVALID_FIELD",
                            "expires_in_hours must be between 1 and 720");

    const std::string token = infrastructure::randomHex(32);
    const std::string tokenHash = infrastructure::sha256Hex(token);

    Json::Value roleList(Json::arrayValue);
    for (const auto& role : roles)
        roleList.append(role);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = transaction.execSqlSync(
                "INSERT INTO member_invitations "
                "(organization_id, token_hash, roles, expires_at, created_by) "
                "VALUES ($1, $2, $3::jsonb, now() + make_interval(hours => $4), $5) "
                "RETURNING id::text AS id, created_at, expires_at",
                context.member.organizationId,
                tokenHash,
                jsonText(roleList),
                static_cast<int>(hours),
                context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "INVITATION_FAILED",
                                    "Could not create the invitation");

            Json::Value payload;
            payload["invitation_id"] = inserted[0]["id"].as<std::string>();
            payload["roles"] = roleList;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "INVITATION_CREATED",
                                             "member_invitation",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);

            auto row = transaction.execSqlSync(
                "SELECT i.id::text AS id, i.roles::text AS roles, i.created_at, "
                "       i.expires_at, i.used_at, i.used_member_id::text AS used_member_id, "
                "       i.revoked_at, false AS is_expired, "
                "       creator.username AS created_by_username "
                "FROM member_invitations i "
                "JOIN members creator ON creator.id = i.created_by "
                "WHERE i.id = $1",
                inserted[0]["id"].as<std::string>());

            Json::Value result;
            result["invitation"] = invitationJson(row[0]);
            result["token"] = token;
            return result;
        });
}

Json::Value MemberLifecycleService::revokeInvitation(
    const AuthContext& context, const std::string& invitationId)
{
    web::requireRole(context, "ADMIN");
    if (!std::regex_match(invitationId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid invitation id");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, used_at, revoked_at "
                "FROM member_invitations "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                invitationId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "INVITATION_NOT_FOUND",
                                    "Invitation not found");
            if (!rows[0]["used_at"].isNull())
                throw web::ApiError(409, "INVITATION_USED",
                                    "A used invitation cannot be revoked");
            if (rows[0]["revoked_at"].isNull())
            {
                transaction.execSqlSync(
                    "UPDATE member_invitations SET revoked_at = now() WHERE id = $1",
                    invitationId);
                Json::Value payload;
                payload["invitation_id"] = invitationId;
                infrastructure::appendAuditEvent(transaction,
                                                 context.member.organizationId,
                                                 context.member.id,
                                                 "INVITATION_REVOKED",
                                                 "member_invitation",
                                                 invitationId,
                                                 payload);
            }

            Json::Value result;
            result["id"] = invitationId;
            result["status"] = "REVOKED";
            return result;
        });
}

Json::Value MemberLifecycleService::createRecovery(const AuthContext& context,
                                                   const std::string& memberId,
                                                   const Json::Value& body)
{
    web::requireRole(context, "ADMIN");
    web::requireVerifiedMfa(context);
    if (!std::regex_match(memberId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid member id");

    const std::int64_t minutes =
        web::optionalInt64(body, "expires_in_minutes", 60);
    if (minutes < 5 || minutes > 1440)
        throw web::ApiError(422,
                            "INVALID_FIELD",
                            "expires_in_minutes must be between 5 and 1440");

    bool resetMfa = true;
    if (body.isMember("reset_mfa"))
    {
        if (!body["reset_mfa"].isBool())
            throw web::ApiError(400, "INVALID_FIELD", "reset_mfa must be a boolean");
        resetMfa = body["reset_mfa"].asBool();
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto members = transaction.execSqlSync(
                "SELECT id::text AS id, username, is_system "
                "FROM members WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                memberId,
                context.member.organizationId);
            if (members.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            if (members[0]["is_system"].as<bool>())
                throw web::ApiError(422, "SYSTEM_MEMBER",
                                    "System accounts cannot be recovered");

            const std::string token = infrastructure::randomHex(32);
            const std::string tokenHash = infrastructure::sha256Hex(token);
            auto inserted = transaction.execSqlSync(
                "INSERT INTO account_recovery_tokens "
                "(organization_id, member_id, token_hash, reset_mfa, expires_at, created_by) "
                "VALUES ($1, $2, $3, $4, now() + make_interval(mins => $5), $6) "
                "RETURNING id::text AS id, expires_at",
                context.member.organizationId,
                memberId,
                tokenHash,
                resetMfa,
                static_cast<int>(minutes),
                context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "RECOVERY_FAILED",
                                    "Could not create the recovery code");

            Json::Value payload;
            payload["member_id"] = memberId;
            payload["recovery_id"] = inserted[0]["id"].as<std::string>();
            payload["reset_mfa"] = resetMfa;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "RECOVERY_CODE_ISSUED",
                                             "member",
                                             memberId,
                                             payload);

            NotificationService::notify(
                transaction,
                context.member.organizationId,
                memberId,
                "SECURITY",
                "Account recovery code issued",
                "An administrator issued a one-time recovery code for your account. "
                "If you did not request help, contact the club administration.",
                "member",
                memberId);

            Json::Value result;
            result["token"] = token;
            result["member_id"] = memberId;
            result["username"] = members[0]["username"].as<std::string>();
            result["reset_mfa"] = resetMfa;
            result["expires_at"] = inserted[0]["expires_at"].as<std::string>();
            return result;
        });
}

Json::Value MemberLifecycleService::registerMember(const Json::Value& body)
{
    const std::string token = web::requireString(body, "token", 64);
    if (!std::regex_match(token, kTokenPattern))
        throw web::ApiError(400, "INVALID_INVITATION",
                            "The invitation code is not valid");

    const std::string username =
        lowerCopy(web::requireString(body, "username", 40));
    const std::string displayName =
        web::requireString(body, "display_name", 200);
    const std::string password = web::requireString(body, "password", 200);
    const std::string error = validationError(username, displayName, password);
    if (!error.empty())
        throw web::ApiError(422, "INVALID_FIELD", error);

    const std::string tokenHash = infrastructure::sha256Hex(token);
    const std::string passwordHash = infrastructure::hashPassword(password);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto invitations = transaction.execSqlSync(
                "SELECT i.id::text AS id, i.organization_id::text AS organization_id, "
                "       i.roles::text AS roles, i.created_by::text AS created_by, "
                "       i.created_at, i.expires_at, i.used_at, i.revoked_at, "
                "       (i.expires_at <= now()) AS is_expired, "
                "       o.slug AS organization_slug "
                "FROM member_invitations i "
                "JOIN organizations o ON o.id = i.organization_id "
                "WHERE i.token_hash = $1 FOR UPDATE OF i",
                tokenHash);
            if (invitations.empty())
                throw web::ApiError(400, "INVALID_INVITATION",
                                    "The invitation code is not valid");
            const auto& invitation = invitations[0];
            if (!invitation["used_at"].isNull() ||
                !invitation["revoked_at"].isNull() ||
                invitation["is_expired"].as<bool>())
                throw web::ApiError(410, "INVITATION_UNAVAILABLE",
                                    "The invitation code is no longer available");

            const std::string organizationId =
                invitation["organization_id"].as<std::string>();
            auto inserted = transaction.execSqlSync(
                "INSERT INTO members "
                "(organization_id, username, display_name, password_hash, status, is_system) "
                "VALUES ($1, $2, $3, $4, 'ACTIVE', false) "
                "ON CONFLICT DO NOTHING RETURNING id::text AS id",
                organizationId,
                username,
                displayName,
                passwordHash);
            if (inserted.empty())
                throw web::ApiError(409, "USERNAME_TAKEN",
                                    "That username is already in use");
            const std::string memberId = inserted[0]["id"].as<std::string>();

            const Json::Value roles = parseJsonArray(invitation["roles"].as<std::string>());
            bool hasMember = false;
            for (const auto& role : roles)
            {
                if (!role.isString())
                    continue;
                const std::string code = upperCopy(role.asString());
                if (assignableRoles().count(code) == 0)
                    continue;
                if (code == "MEMBER")
                    hasMember = true;
                transaction.execSqlSync(
                    "INSERT INTO member_roles (member_id, role_code, granted_by) "
                    "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING",
                    memberId,
                    code,
                    invitation["created_by"].as<std::string>());
            }
            if (!hasMember)
            {
                transaction.execSqlSync(
                    "INSERT INTO member_roles (member_id, role_code, granted_by) "
                    "VALUES ($1, 'MEMBER', $2) ON CONFLICT DO NOTHING",
                    memberId,
                    invitation["created_by"].as<std::string>());
            }

            transaction.execSqlSync(
                "INSERT INTO wallets (organization_id, owner_member_id, kind) "
                "VALUES ($1, $2, 'MEMBER')",
                organizationId,
                memberId);
            XpService::grantGenesisIfNeeded(transaction,
                                            organizationId,
                                            memberId,
                                            invitation["created_by"].as<std::string>());

            transaction.execSqlSync(
                "UPDATE member_invitations "
                "SET used_at = now(), used_member_id = $2 WHERE id = $1",
                invitation["id"].as<std::string>(),
                memberId);

            Json::Value payload;
            payload["member_id"] = memberId;
            payload["username"] = username;
            payload["invitation_id"] = invitation["id"].as<std::string>();
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             invitation["created_by"].as<std::string>(),
                                             "MEMBER_REGISTERED",
                                             "member",
                                             memberId,
                                             payload);

            Json::Value member;
            member["id"] = memberId;
            member["username"] = username;
            member["display_name"] = displayName;
            member["status"] = "ACTIVE";
            member["organization_slug"] =
                invitation["organization_slug"].as<std::string>();

            Json::Value result;
            result["member"] = member;
            return result;
        });
}

Json::Value MemberLifecycleService::recoverAccount(const Json::Value& body)
{
    const std::string token = web::requireString(body, "token", 64);
    if (!std::regex_match(token, kTokenPattern))
        throw web::ApiError(400, "INVALID_RECOVERY",
                            "The recovery code is not valid");
    const std::string newPassword = web::requireString(body, "new_password", 200);
    if (newPassword.size() < 12 || newPassword.size() > 200)
        throw web::ApiError(422, "WEAK_PASSWORD",
                            "The password must be 12-200 characters");

    const std::string tokenHash = infrastructure::sha256Hex(token);
    const std::string passwordHash = infrastructure::hashPassword(newPassword);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto tokens = transaction.execSqlSync(
                "SELECT id::text AS id, organization_id::text AS organization_id, "
                "       member_id::text AS member_id, created_by::text AS created_by, "
                "       reset_mfa, used_at, expires_at, (expires_at <= now()) AS is_expired "
                "FROM account_recovery_tokens WHERE token_hash = $1 FOR UPDATE",
                tokenHash);
            if (tokens.empty())
                throw web::ApiError(400, "INVALID_RECOVERY",
                                    "The recovery code is not valid");
            const auto& recovery = tokens[0];
            if (!recovery["used_at"].isNull() || recovery["is_expired"].as<bool>())
                throw web::ApiError(410, "RECOVERY_UNAVAILABLE",
                                    "The recovery code is no longer available");

            const std::string memberId = recovery["member_id"].as<std::string>();
            const std::string organizationId =
                recovery["organization_id"].as<std::string>();
            const bool resetMfa = recovery["reset_mfa"].as<bool>();

            auto members = transaction.execSqlSync(
                "SELECT id::text AS id, username FROM members "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                memberId,
                organizationId);
            if (members.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");

            transaction.execSqlSync(
                "UPDATE members SET password_hash = $2, "
                "  mfa_enabled = CASE WHEN $3 THEN false ELSE mfa_enabled END, "
                "  mfa_secret = CASE WHEN $3 THEN NULL ELSE mfa_secret END, "
                "  last_totp_step = 0 "
                "WHERE id = $1",
                memberId,
                passwordHash,
                resetMfa);
            transaction.execSqlSync("DELETE FROM sessions WHERE member_id = $1",
                                    memberId);
            transaction.execSqlSync(
                "UPDATE account_recovery_tokens SET used_at = now() WHERE id = $1",
                recovery["id"].as<std::string>());

            Json::Value payload;
            payload["member_id"] = memberId;
            payload["reset_mfa"] = resetMfa;
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             recovery["created_by"].as<std::string>(),
                                             "ACCOUNT_RECOVERED",
                                             "member",
                                             memberId,
                                             payload);

            NotificationService::notify(
                transaction,
                organizationId,
                memberId,
                "SECURITY",
                "Password reset",
                resetMfa
                    ? "Your password was reset and multi-factor authentication was cleared. "
                      "Enrol a new authenticator the next time you sign in."
                    : "Your password was reset. Your existing multi-factor authentication "
                      "remains in place.",
                "member",
                memberId);

            Json::Value result;
            result["username"] = members[0]["username"].as<std::string>();
            result["status"] = "ok";
            result["mfa_reset"] = resetMfa;
            return result;
        });
}

}  // namespace dcms::application
