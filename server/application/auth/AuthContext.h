#pragma once

#include <drogon/HttpRequest.h>

#include <optional>
#include <string>
#include <vector>

namespace dcms::application {

struct MemberIdentity
{
    std::string id;
    std::string organizationId;
    std::string organizationName;
    std::string organizationSlug;
    std::string deploymentProfile;
    std::string username;
    std::string displayName;
    bool mfaEnabled{false};
    bool mustChangePassword{false};
    std::vector<std::string> roles;

    bool hasRole(const std::string& code) const;
};

struct AuthContext
{
    MemberIdentity member;
    std::string sessionId;
    std::string csrfToken;
    bool sessionMfaVerified{false};

    bool hasVerifiedMfa() const
    {
        return member.mfaEnabled && sessionMfaVerified;
    }
};

std::optional<AuthContext> findAuthContext(
    const drogon::HttpRequestPtr& request);

}  // namespace dcms::application
