#include "application/auth/AuthContext.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>

#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"
#include "infrastructure/database/repositories/AuthContextRepository.h"

namespace dcms::application {

bool MemberIdentity::hasRole(const std::string& code) const
{
    return std::find(roles.begin(), roles.end(), code) != roles.end();
}

std::optional<AuthContext> findAuthContext(
    const drogon::HttpRequestPtr& request)
{
    const std::string token = request->getCookie(
        infrastructure::runtimeConfig().sessionCookieName());
    if (token.empty() || token.size() < 32 || token.size() > 128)
        return std::nullopt;

    const std::string tokenHash =
        infrastructure::sha256Hex(token);

    auto result = infrastructure::repositories::AuthContextRepository::selectSessions(infrastructure::Database::client(), tokenHash);
    if (result.empty())
        return std::nullopt;

    AuthContext context;
    const auto& row = result[0];
    context.sessionId = row["session_id"].as<std::string>();
    context.csrfToken = row["csrf_token"].as<std::string>();
    context.sessionMfaVerified = row["mfa_verified"].as<bool>();
    context.member.id = row["member_id"].as<std::string>();
    context.member.organizationId = row["organization_id"].as<std::string>();
    context.member.username = row["username"].as<std::string>();
    context.member.displayName = row["display_name"].as<std::string>();
    context.member.mfaEnabled = row["mfa_enabled"].as<bool>();
    context.member.mustChangePassword =
        row["must_change_password"].as<bool>();
    context.member.organizationName =
        row["organization_name"].as<std::string>();
    context.member.organizationSlug =
        row["organization_slug"].as<std::string>();
    context.member.deploymentProfile =
        row["deployment_profile"].as<std::string>();

    auto roles = infrastructure::repositories::AuthContextRepository::selectMemberRoles(infrastructure::Database::client(), context.member.id);
    for (const auto& roleRow : roles)
        context.member.roles.push_back(roleRow["role_code"].as<std::string>());

    return context;
}

}  // namespace dcms::application
