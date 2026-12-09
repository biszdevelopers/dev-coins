#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class PrintService
{
  public:
    static Json::Value listEditions(const AuthContext& context);
    static Json::Value createEdition(const AuthContext& context,
                                     const Json::Value& body);
    static Json::Value setEditionStatus(const AuthContext& context,
                                        const std::string& id,
                                        const Json::Value& body);
    static Json::Value listOrders(const AuthContext& context, int limit);
    static Json::Value createOrder(const AuthContext& context,
                                   const std::string& editionId,
                                   const Json::Value& body,
                                   const std::string& idempotencyKey);
    static Json::Value approveOrder(const AuthContext& context,
                                    const std::string& orderId);
    static Json::Value startBatch(const AuthContext& context,
                                  const std::string& orderId,
                                  const Json::Value& body);
    static Json::Value markReady(const AuthContext& context,
                                 const std::string& orderId);
    static Json::Value markDelivered(const AuthContext& context,
                                     const std::string& orderId,
                                     const Json::Value& body);

    static Json::Value setShipment(const AuthContext& context,
                                   const std::string& orderId,
                                   const Json::Value& body);

    struct BatchExport
    {
        std::string filename;
        std::string csv;
    };

    static BatchExport exportBatch(const AuthContext& context,
                                   const std::string& batchCode);
    static Json::Value cancelOrder(const AuthContext& context,
                                   const std::string& orderId);
    static Json::Value requestReprint(const AuthContext& context,
                                      const std::string& orderId,
                                      const Json::Value& body);
    static Json::Value resolveDefect(const AuthContext& context,
                                     const std::string& orderId,
                                     const Json::Value& body);
};

}  // namespace dcms::application
