#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class AbuseFlagService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value scan(const AuthContext& context);
    static Json::Value review(const AuthContext& context,
                              const std::string& id,
                              const Json::Value& body);
    static int scanDue();
};

}  // namespace dcms::application
