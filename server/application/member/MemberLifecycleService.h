#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class MemberLifecycleService
{
  public:
    static Json::Value listInvitations(const AuthContext& context);

    static Json::Value createInvitation(const AuthContext& context,
                                        const Json::Value& body);

    static Json::Value revokeInvitation(const AuthContext& context,
                                        const std::string& invitationId);

    static Json::Value createRecovery(const AuthContext& context,
                                      const std::string& memberId,
                                      const Json::Value& body);

    static Json::Value resetMemberPassword(const AuthContext& context,
                                           const std::string& memberId,
                                           const Json::Value& body);

    // Public endpoints. The invitation or recovery token is the credential.
    static Json::Value registerMember(const Json::Value& body);

    static Json::Value recoverAccount(const Json::Value& body);
};

}  // namespace dcms::application
