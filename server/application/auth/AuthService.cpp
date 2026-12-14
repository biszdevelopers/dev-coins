#include "application/auth/AuthService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <ctime>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/configuration/Config.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

constexpr std::size_t kMaximumUserAgentLength = 500;

std::string trimTo(const std::string& value, std::size_t maximum)
{
    return value.size() > maximum ? value.substr(0, maximum) : value;
}

std::vector<std::string> loadRoles(const std::string& memberId)
{
    std::vector<std::string> roles;
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT role_code FROM member_roles WHERE member_id = $1 "
        "ORDER BY role_code",
        memberId);
    for (const auto& row : rows)
        roles.push_back(row["role_code"].as<std::string>());
    return roles;
}

long long currentUnixSeconds()
{
    return static_cast<long long>(std::time(nullptr));
}

Json::Value emptyPayload()
{
    return Json::Value(Json::objectValue);
}

}  // namespace

LoginSession AuthService::login(const std::string& username,
                                const std::string& password,
                                const std::string& totpCode,
                                const std::string& organizationSlug,
                                const std::string& ipAddress,
                                const std::string& userAgent,
                                const std::string& previousSessionId)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT m.id::text AS id, m.organization_id::text AS organization_id, "
        "       m.username, m.display_name, m.password_hash, m.mfa_enabled, "
        "       m.mfa_secret, o.name AS organization_name, "
        "       o.slug AS organization_slug, o.deployment_profile "
        "FROM members m "
        "JOIN organizations o ON o.id = m.organization_id "
        "WHERE lower(m.username) = lower($1) "
        "  AND m.status = 'ACTIVE' AND m.is_system = false "
        "  AND ($2 = '' OR lower(o.slug) = lower($2)) "
        "ORDER BY o.created_at ASC, m.created_at ASC, m.id ASC "
        "LIMIT 2",
        username,
        organizationSlug);
    if (rows.empty())
        throw web::ApiError(401, "INVALID_CREDENTIALS",
                            "Invalid username or password");

    bool passwordMatches = false;
    for (const auto& candidate : rows)
    {
        if (infrastructure::verifyPassword(
                candidate["password_hash"].as<std::string>(), password))
        {
            passwordMatches = true;
            break;
        }
    }
    if (!passwordMatches)
    {
        // Equalize the expensive path for unknown usernames.
        static const std::string dummyHash =
            infrastructure::hashPassword("dcms-dummy-password-value");
        infrastructure::verifyPassword(dummyHash, password);
        throw web::ApiError(401, "INVALID_CREDENTIALS",
                            "Invalid username or password");
    }
    // Only reveal the ambiguity after a correct password, otherwise this
    // branch is an unauthenticated username oracle.
    if (rows.size() > 1)
    {
        int matchingRows = 0;
        for (const auto& candidate : rows)
        {
            if (infrastructure::verifyPassword(
                    candidate["password_hash"].as<std::string>(), password))
                ++matchingRows;
        }
        if (matchingRows > 1)
            throw web::ApiError(
                409,
                "ORGANIZATION_REQUIRED",
                "This username exists in more than one organisation; supply "
                "organization_slug when signing in");
    }

    std::size_t selectedIndex = 0;
    if (rows.size() > 1)
    {
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            if (infrastructure::verifyPassword(
                    rows[index]["password_hash"].as<std::string>(), password))
            {
                selectedIndex = index;
                break;
            }
        }
    }
    const auto& row = rows[selectedIndex];

    bool mfaVerified = false;
    long long matchedStep = 0;
    if (row["mfa_enabled"].as<bool>())
    {
        if (totpCode.empty())
        {
            Json::Value details;
            details["mfa_required"] = true;
            throw web::ApiError(401, "MFA_REQUIRED",
                                "A verification code is required", details);
        }
        if (row["mfa_secret"].isNull())
            throw web::ApiError(401, "INVALID_CREDENTIALS",
                                "Invalid username or password");
        std::string secret;
        try
        {
            secret = infrastructure::decryptMfaSecret(
                row["mfa_secret"].as<std::string>(),
                infrastructure::runtimeConfig().mfaKeyHex);
        }
        catch (const std::exception&)
        {
            throw web::ApiError(401, "INVALID_CREDENTIALS",
                                "Invalid username or password");
        }
        if (!infrastructure::verifyTotp(secret,
                                        totpCode,
                                        currentUnixSeconds(),
                                        &matchedStep))
            throw web::ApiError(401, "INVALID_CREDENTIALS",
                                "Invalid username or password");
        mfaVerified = true;
    }

    MemberIdentity member;
    member.id = row["id"].as<std::string>();
    member.organizationId = row["organization_id"].as<std::string>();
    member.organizationName = row["organization_name"].as<std::string>();
    member.organizationSlug = row["organization_slug"].as<std::string>();
    member.deploymentProfile = row["deployment_profile"].as<std::string>();
    member.username = row["username"].as<std::string>();
    member.displayName = row["display_name"].as<std::string>();
    member.mfaEnabled = row["mfa_enabled"].as<bool>();
    member.roles = loadRoles(member.id);

    const std::string token = infrastructure::randomHex(32);
    const std::string csrfToken = infrastructure::randomHex(32);
    const std::string tokenHash = infrastructure::sha256Hex(token);
    const int ttlHours =
        std::max(1, infrastructure::runtimeConfig().sessionTtlHours);
    const std::string safeUserAgent = trimTo(userAgent, kMaximumUserAgentLength);

    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        if (mfaVerified)
        {
            auto locked = transaction.execSqlSync(
                "SELECT last_totp_step FROM members WHERE id = $1 FOR UPDATE",
                member.id);
            const long long lastStep =
                locked.empty() ? 0 : locked[0]["last_totp_step"].as<long long>();
            if (matchedStep <= lastStep)
                throw web::ApiError(401, "INVALID_CREDENTIALS",
                                    "Invalid username or password");
            transaction.execSqlSync(
                "UPDATE members SET last_totp_step = $2 WHERE id = $1",
                member.id,
                matchedStep);
        }
        if (!previousSessionId.empty())
        {
            transaction.execSqlSync("DELETE FROM sessions WHERE id = $1",
                                    previousSessionId);
        }
        transaction.execSqlSync(
            "INSERT INTO sessions "
            "(member_id, token_hash, csrf_token, expires_at, ip_address, "
            " user_agent, mfa_verified, mfa_verified_at) "
            "VALUES ($1, $2, $3, now() + ($4::int * interval '1 hour'), "
            "        $5, $6, $7, CASE WHEN $7 THEN now() ELSE NULL END)",
            member.id,
            tokenHash,
            csrfToken,
            ttlHours,
            ipAddress,
            safeUserAgent,
            mfaVerified);
        infrastructure::appendAuditEvent(transaction,
                                         member.organizationId,
                                         member.id,
                                         "LOGIN_SUCCEEDED",
                                         "member",
                                         member.id,
                                         emptyPayload());
    });

    LoginSession session;
    session.token = token;
    session.csrfToken = csrfToken;
    session.member = member;
    return session;
}

void AuthService::logout(const AuthContext& context)
{
    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        transaction.execSqlSync(
            "DELETE FROM sessions WHERE id = $1 AND member_id = $2",
            context.sessionId,
            context.member.id);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "LOGOUT_SUCCEEDED",
                                         "member",
                                         context.member.id,
                                         emptyPayload());
    });
}

void AuthService::changePassword(const AuthContext& context,
                                 const std::string& currentPassword,
                                 const std::string& newPassword,
                                 const std::string& code)
{
    if (newPassword.size() < 12 || newPassword.size() > 200)
        throw web::ApiError(422, "WEAK_PASSWORD",
                            "The new password must be 12-200 characters");

    const std::string newHash = infrastructure::hashPassword(newPassword);

    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT password_hash, mfa_enabled, mfa_secret, last_totp_step "
            "FROM members "
            "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' "
            "FOR UPDATE",
            context.member.id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(401, "UNAUTHENTICATED",
                                "A valid session is required");
        if (!infrastructure::verifyPassword(
                rows[0]["password_hash"].as<std::string>(), currentPassword))
            throw web::ApiError(401, "INVALID_CREDENTIALS",
                                "The current password is incorrect");

        long long matchedStep =
            rows[0]["last_totp_step"].as<long long>();
        if (rows[0]["mfa_enabled"].as<bool>())
        {
            // A stolen session cookie must not be enough to take over the
            // account, so a fresh authenticator code is required here.
            if (code.empty())
                throw web::ApiError(403, "MFA_CODE_REQUIRED",
                                    "An authenticator code is required to "
                                    "change the password");
            if (rows[0]["mfa_secret"].isNull())
                throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                    "MFA enrollment is incomplete");
            std::string secret;
            try
            {
                secret = infrastructure::decryptMfaSecret(
                    rows[0]["mfa_secret"].as<std::string>(),
                    infrastructure::runtimeConfig().mfaKeyHex);
            }
            catch (const std::exception&)
            {
                throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                    "MFA enrollment is incomplete");
            }
            if (!infrastructure::verifyTotp(
                    secret, code, currentUnixSeconds(), &matchedStep))
                throw web::ApiError(401, "INVALID_CODE",
                                    "The verification code is invalid");
            if (matchedStep <= rows[0]["last_totp_step"].as<long long>())
                throw web::ApiError(401, "INVALID_CODE",
                                    "The verification code has already been used");
        }

        transaction.execSqlSync(
            "UPDATE members SET password_hash = $3, last_totp_step = $4 "
            "WHERE id = $1 AND organization_id = $2",
            context.member.id,
            context.member.organizationId,
            newHash,
            matchedStep);
        transaction.execSqlSync(
            "DELETE FROM sessions WHERE member_id = $1 AND id <> $2",
            context.member.id,
            context.sessionId);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "PASSWORD_CHANGED",
                                         "member",
                                         context.member.id,
                                         emptyPayload());
    });
}

MfaEnrollment AuthService::beginMfaEnrollment(const AuthContext& context,
                                             const std::string& currentPassword)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> MfaEnrollment {
            auto rows = transaction.execSqlSync(
                "SELECT password_hash, mfa_enabled FROM members "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                context.member.id,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(401, "UNAUTHENTICATED",
                                    "A valid session is required");
            if (!infrastructure::verifyPassword(
                    rows[0]["password_hash"].as<std::string>(), currentPassword))
                throw web::ApiError(401, "INVALID_CREDENTIALS",
                                    "The current password is incorrect");
            if (rows[0]["mfa_enabled"].as<bool>())
                throw web::ApiError(409, "MFA_ALREADY_ENABLED",
                                    "Multi-factor authentication is already enabled");

            const std::string secret = infrastructure::generateTotpSecret();
            const std::string encrypted = infrastructure::encryptMfaSecret(
                secret, infrastructure::runtimeConfig().mfaKeyHex);
            transaction.execSqlSync(
                "UPDATE members SET mfa_secret = $3, mfa_enabled = false "
                "WHERE id = $1 AND organization_id = $2",
                context.member.id,
                context.member.organizationId,
                encrypted);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "MFA_ENROLLMENT_STARTED",
                                             "member",
                                             context.member.id,
                                             emptyPayload());

            MfaEnrollment enrollment;
            enrollment.secret = secret;
            enrollment.otpauthUri =
                "otpauth://totp/DCMS:" + context.member.username +
                "?secret=" + secret +
                "&issuer=DCMS&algorithm=SHA256&digits=6&period=30";
            return enrollment;
        });
}

void AuthService::confirmMfaEnrollment(const AuthContext& context,
                                       const std::string& code)
{
    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT mfa_enabled, mfa_secret, last_totp_step FROM members "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            context.member.id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(401, "UNAUTHENTICATED",
                                "A valid session is required");
        if (rows[0]["mfa_enabled"].as<bool>())
            throw web::ApiError(409, "MFA_ALREADY_ENABLED",
                                "Multi-factor authentication is already enabled");
        if (rows[0]["mfa_secret"].isNull())
            throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                "Start MFA enrollment first");

        std::string secret;
        try
        {
            secret = infrastructure::decryptMfaSecret(
                rows[0]["mfa_secret"].as<std::string>(),
                infrastructure::runtimeConfig().mfaKeyHex);
        }
        catch (const std::exception&)
        {
            throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                "Start MFA enrollment first");
        }
        long long matchedStep = 0;
        bool valid = false;
        try
        {
            valid = infrastructure::verifyTotp(secret,
                                               code,
                                               currentUnixSeconds(),
                                               &matchedStep);
        }
        catch (const std::exception&)
        {
            valid = false;
        }
        if (!valid)
            throw web::ApiError(401, "INVALID_CODE",
                                "The verification code is invalid");
        const long long lastStep = rows[0]["last_totp_step"].as<long long>();
        if (matchedStep <= lastStep)
            throw web::ApiError(401, "INVALID_CODE",
                                "The verification code has already been used");

        transaction.execSqlSync(
            "UPDATE members SET mfa_enabled = true, last_totp_step = $3 "
            "WHERE id = $1 AND organization_id = $2",
            context.member.id,
            context.member.organizationId,
            matchedStep);
        transaction.execSqlSync(
            "UPDATE sessions SET mfa_verified = true, mfa_verified_at = now() "
            "WHERE id = $1 AND member_id = $2",
            context.sessionId,
            context.member.id);
        transaction.execSqlSync(
            "DELETE FROM sessions WHERE member_id = $1 AND id <> $2",
            context.member.id,
            context.sessionId);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "MFA_ENABLED",
                                         "member",
                                         context.member.id,
                                         emptyPayload());
    });
}

void AuthService::disableMfa(const AuthContext& context,
                             const std::string& currentPassword,
                             const std::string& code)
{
    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT password_hash, mfa_enabled, mfa_secret, last_totp_step "
            "FROM members "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            context.member.id,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(401, "UNAUTHENTICATED",
                                "A valid session is required");
        if (!infrastructure::verifyPassword(
                rows[0]["password_hash"].as<std::string>(), currentPassword))
            throw web::ApiError(401, "INVALID_CREDENTIALS",
                                "The current password is incorrect");
        if (!rows[0]["mfa_enabled"].as<bool>())
            throw web::ApiError(409, "MFA_NOT_ENABLED",
                                "Multi-factor authentication is not enabled");
        if (rows[0]["mfa_secret"].isNull())
            throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                "MFA enrollment is incomplete");

        std::string secret;
        try
        {
            secret = infrastructure::decryptMfaSecret(
                rows[0]["mfa_secret"].as<std::string>(),
                infrastructure::runtimeConfig().mfaKeyHex);
        }
        catch (const std::exception&)
        {
            throw web::ApiError(409, "MFA_NOT_ENROLLED",
                                "MFA enrollment is incomplete");
        }
        long long matchedStep = 0;
        if (!infrastructure::verifyTotp(secret,
                                        code,
                                        currentUnixSeconds(),
                                        &matchedStep))
            throw web::ApiError(401, "INVALID_CODE",
                                "The verification code is invalid");
        if (matchedStep <= rows[0]["last_totp_step"].as<long long>())
            throw web::ApiError(401, "INVALID_CODE",
                                "The verification code has already been used");

        transaction.execSqlSync(
            "UPDATE members SET mfa_enabled = false, mfa_secret = NULL, "
            "last_totp_step = $3 WHERE id = $1 AND organization_id = $2",
            context.member.id,
            context.member.organizationId,
            matchedStep);
        transaction.execSqlSync(
            "UPDATE sessions SET mfa_verified = false, mfa_verified_at = NULL "
            "WHERE id = $1 AND member_id = $2",
            context.sessionId,
            context.member.id);
        transaction.execSqlSync(
            "DELETE FROM sessions WHERE member_id = $1 AND id <> $2",
            context.member.id,
            context.sessionId);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "MFA_DISABLED",
                                         "member",
                                         context.member.id,
                                         emptyPayload());
    });
}

Json::Value AuthService::memberProfile(const MemberIdentity& member)
{
    Json::Value profile;
    profile["id"] = member.id;
    profile["username"] = member.username;
    profile["display_name"] = member.displayName;
    profile["mfa_enabled"] = member.mfaEnabled;

    Json::Value roles(Json::arrayValue);
    for (const auto& role : member.roles)
        roles.append(role);
    profile["roles"] = roles;

    Json::Value organization;
    organization["id"] = member.organizationId;
    organization["name"] = member.organizationName;
    organization["slug"] = member.organizationSlug;
    organization["deployment_profile"] = member.deploymentProfile;
    profile["organization"] = organization;

    return profile;
}

}  // namespace dcms::application
