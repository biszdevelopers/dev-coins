#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

struct LoginSession
{
    std::string token;
    std::string csrfToken;
    MemberIdentity member;
};

struct MfaEnrollment
{
    std::string secret;
    std::string otpauthUri;
};

class AuthService
{
  public:
    static LoginSession login(const std::string& username,
                              const std::string& password,
                              const std::string& totpCode,
                              const std::string& organizationSlug,
                              const std::string& ipAddress,
                              const std::string& userAgent,
                              const std::string& previousSessionId);

    static void logout(const AuthContext& context);
    static void changePassword(const AuthContext& context,
                               const std::string& currentPassword,
                               const std::string& newPassword,
                               const std::string& code);

    static MfaEnrollment beginMfaEnrollment(const AuthContext& context,
                                             const std::string& currentPassword);
    static void confirmMfaEnrollment(const AuthContext& context,
                                     const std::string& code);
    static void disableMfa(const AuthContext& context,
                           const std::string& currentPassword,
                           const std::string& code);

    static Json::Value memberProfile(const MemberIdentity& member);
};

}  // namespace dcms::application
