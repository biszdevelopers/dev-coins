#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class AiSubsidyService
{
  public:
    static Json::Value models(const AuthContext& context);

    static Json::Value eligibility(const AuthContext& context);

    static Json::Value createModel(const AuthContext& context,
                                   const Json::Value& body);

    static Json::Value claims(const AuthContext& context,
                              const std::string& status,
                              int limit,
                              int offset);

    static Json::Value claim(const AuthContext& context,
                             const std::string& claimId);

    static Json::Value createClaim(const AuthContext& context,
                                   const std::string& idempotencyKey,
                                   const Json::Value& body);

    static Json::Value reviewClaim(const AuthContext& context,
                                   const std::string& claimId,
                                   const Json::Value& body);

    static Json::Value cancelClaim(const AuthContext& context,
                                   const std::string& claimId);

    static Json::Value appeals(const AuthContext& context,
                               bool mineOnly,
                               int limit);
    static Json::Value createAppeal(const AuthContext& context,
                                    const std::string& claimId,
                                    const Json::Value& body);
    static Json::Value decideAppeal(const AuthContext& context,
                                    const std::string& appealId,
                                    const Json::Value& body);
};

}  // namespace dcms::application
