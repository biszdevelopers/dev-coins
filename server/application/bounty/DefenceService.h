#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class DefenceService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value schedule(const AuthContext& context,
                                const std::string& submissionId,
                                const Json::Value& body);
    static Json::Value ask(const AuthContext& context,
                           const std::string& defenceId,
                           const Json::Value& body);
    static Json::Value respond(const AuthContext& context,
                               const std::string& defenceId,
                               const Json::Value& body);
    static Json::Value complete(const AuthContext& context,
                                const std::string& defenceId,
                                const Json::Value& body);
    static Json::Value decline(const AuthContext& context,
                               const std::string& defenceId);
};

}  // namespace dcms::application
