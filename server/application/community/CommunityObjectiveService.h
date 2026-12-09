#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class CommunityObjectiveService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value create(const AuthContext& context,
                              const Json::Value& body);
    static Json::Value cancel(const AuthContext& context,
                              const std::string& id);
    static Json::Value settle(const AuthContext& context,
                              const std::string& id);
    static int settleDue();
};

}  // namespace dcms::application
