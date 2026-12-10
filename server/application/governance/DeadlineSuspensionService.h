#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class DeadlineSuspensionService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value create(const AuthContext& context,
                              const Json::Value& body);
};

}  // namespace dcms::application
