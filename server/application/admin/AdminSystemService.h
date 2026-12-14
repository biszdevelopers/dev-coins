#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class AdminSystemService
{
  public:
    static Json::Value overview(const AuthContext& context);
    static Json::Value auditEvents(const AuthContext& context,
                                   int limit,
                                   int offset);
    static Json::Value settings(const AuthContext& context);
    static Json::Value updateSettings(const AuthContext& context,
                                      const Json::Value& body);

    static Json::Value members(const AuthContext& context,
                               const std::string& query,
                               const std::string& status,
                               const std::string& role,
                               int limit,
                               int offset);
    static Json::Value setMemberRoles(const AuthContext& context,
                                      const std::string& memberId,
                                      const Json::Value& body);
};

}  // namespace dcms::application
