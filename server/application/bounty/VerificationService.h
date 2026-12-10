#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class VerificationService
{
  public:
    static Json::Value get(const AuthContext& context,
                           const std::string& submissionId);
    static Json::Value save(const AuthContext& context,
                            const std::string& submissionId,
                            const Json::Value& body);
};

}  // namespace dcms::application
