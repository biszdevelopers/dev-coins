#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class ContentProposalService
{
  public:
    static Json::Value list(const AuthContext& context);
    static Json::Value create(const AuthContext& context,
                              const Json::Value& body);
    static Json::Value review(const AuthContext& context,
                              const std::string& id,
                              const Json::Value& body);
};

}  // namespace dcms::application
