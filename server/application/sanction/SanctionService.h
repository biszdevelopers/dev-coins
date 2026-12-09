#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class SanctionService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value propose(const AuthContext& context,
                               const Json::Value& body);
    static Json::Value approve(const AuthContext& context,
                               const std::string& id,
                               const Json::Value& body);
    static Json::Value reject(const AuthContext& context,
                              const std::string& id,
                              const Json::Value& body);
    static Json::Value appeal(const AuthContext& context,
                              const std::string& id,
                              const Json::Value& body);
    static Json::Value decideAppeal(const AuthContext& context,
                                    const std::string& id,
                                    const Json::Value& body);
    static int expireSanctions();
};

}  // namespace dcms::application
