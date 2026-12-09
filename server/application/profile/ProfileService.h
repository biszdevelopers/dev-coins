#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class ProfileService
{
  public:
    static Json::Value me(const AuthContext& context);
    static Json::Value update(const AuthContext& context, const Json::Value& body);
    static Json::Value profile(const AuthContext& context,
                               const std::string& username);
    static Json::Value leaderboard(const AuthContext& context);
    static Json::Value awardMastery(const AuthContext& context,
                                    const Json::Value& body);
};

}  // namespace dcms::application
