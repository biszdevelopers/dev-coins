#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class AssetLifecycleService
{
  public:
    static Json::Value events(const AuthContext& context,
                              const std::string& assetId);
    static Json::Value recordEvent(const AuthContext& context,
                                   const std::string& assetId,
                                   const Json::Value& body);
    static Json::Value disposals(const AuthContext& context);
    static Json::Value proposeDisposal(const AuthContext& context,
                                       const std::string& assetId,
                                       const Json::Value& body);
    static Json::Value decideDisposal(const AuthContext& context,
                                      const std::string& disposalId,
                                      const Json::Value& body);
};

}  // namespace dcms::application
