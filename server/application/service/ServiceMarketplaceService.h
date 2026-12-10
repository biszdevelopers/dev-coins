#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class ServiceMarketplaceService
{
  public:
    static Json::Value listings(const AuthContext& context);
    static Json::Value createListing(const AuthContext& context,
                                     const Json::Value& body);
    static Json::Value cancelListing(const AuthContext& context,
                                     const std::string& listingId);
    static Json::Value openOrder(const AuthContext& context,
                                 const std::string& listingId);
    static Json::Value orders(const AuthContext& context);
    static Json::Value deliver(const AuthContext& context,
                               const std::string& orderId,
                               const Json::Value& body);
    static Json::Value complete(const AuthContext& context,
                                const std::string& orderId);
    static Json::Value dispute(const AuthContext& context,
                               const std::string& orderId,
                               const Json::Value& body);
    static Json::Value resolve(const AuthContext& context,
                               const std::string& orderId,
                               const Json::Value& body);
};

}  // namespace dcms::application
