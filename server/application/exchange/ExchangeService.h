#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

// Continuous double-auction exchange. Money is always integer DC minor units.
// Every mutation runs in one transaction and locks its market row first so one
// market's book, escrow, holdings, ledger and audit changes are serialized.
class ExchangeService
{
  public:
    static Json::Value listMarkets(const AuthContext& auth);
    static Json::Value marketBook(const AuthContext& auth,
                                  const std::string& marketId);
    static Json::Value marketTrades(const AuthContext& auth,
                                    const std::string& marketId,
                                    int limit);
    static Json::Value marketHoldings(const AuthContext& auth,
                                      const std::string& marketId);
    static Json::Value memberOrders(const AuthContext& auth);
    static Json::Value placeOrder(const AuthContext& auth,
                                  const Json::Value& body,
                                  const std::string& idempotencyKey);
    static Json::Value cancelOrder(const AuthContext& auth,
                                   const std::string& orderId);
    static Json::Value placeTreasuryOrder(const AuthContext& auth,
                                          const std::string& marketId,
                                          const Json::Value& body,
                                          const std::string& idempotencyKey);
    static Json::Value allocateHoldings(const AuthContext& auth,
                                        const std::string& marketId,
                                        const Json::Value& body,
                                        const std::string& idempotencyKey);
    static Json::Value tradeDetail(const AuthContext& auth,
                                   const std::string& tradeId);
};

}  // namespace dcms::application
