#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class TreasuryCommerceService
{
  public:
    static Json::Value budget(const AuthContext& context);

    static Json::Value listSuppliers(const AuthContext& context);
    static Json::Value createSupplier(const AuthContext& context,
                                      const Json::Value& body);

    static Json::Value listProcurement(const AuthContext& context,
                                       const std::string& status,
                                       int limit);
    static Json::Value createProcurement(const AuthContext& context,
                                         const Json::Value& body);
    static Json::Value procurementDetail(const AuthContext& context,
                                         const std::string& id);
    static Json::Value approveProcurement(const AuthContext& context,
                                          const std::string& id,
                                          const Json::Value& body);
    static Json::Value markOrdered(const AuthContext& context,
                                   const std::string& id);
    static Json::Value receiveProcurement(const AuthContext& context,
                                          const std::string& id,
                                          const Json::Value& body);
    static Json::Value cancelProcurement(const AuthContext& context,
                                         const std::string& id,
                                         const Json::Value& body);

    static Json::Value listRequests(const AuthContext& context,
                                    const std::string& status,
                                    int limit);
    static Json::Value createRequest(const AuthContext& context,
                                     const Json::Value& body);
    static Json::Value decideRequest(const AuthContext& context,
                                     const std::string& id,
                                     const Json::Value& body);

    static Json::Value listShopItems(const AuthContext& context);
    static Json::Value createShopItem(const AuthContext& context,
                                      const Json::Value& body);
    static Json::Value withdrawShopItem(const AuthContext& context,
                                        const std::string& id);
    static Json::Value listOrders(const AuthContext& context, int limit);
    static Json::Value createOrder(const AuthContext& context,
                                   const std::string& itemId,
                                   const Json::Value& body,
                                   const std::string& idempotencyKey);
    static Json::Value confirmDelivery(const AuthContext& context,
                                       const std::string& orderId,
                                       const Json::Value& body);
    static Json::Value cancelOrder(const AuthContext& context,
                                   const std::string& orderId);
    static Json::Value disputeOrder(const AuthContext& context,
                                    const std::string& orderId,
                                    const Json::Value& body);
    static Json::Value resolveDispute(const AuthContext& context,
                                      const std::string& orderId,
                                      const Json::Value& body);
};

}  // namespace dcms::application
