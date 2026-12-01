#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class ExchangeController
    : public drogon::HttpController<ExchangeController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ExchangeController::listMarkets, "/api/v1/markets",
                  drogon::Get);
    ADD_METHOD_TO(ExchangeController::marketBook,
                  "/api/v1/markets/{id}/book", drogon::Get);
    ADD_METHOD_TO(ExchangeController::marketTrades,
                  "/api/v1/markets/{id}/trades", drogon::Get);
    ADD_METHOD_TO(ExchangeController::marketHoldings,
                  "/api/v1/markets/{id}/holdings", drogon::Get);
    ADD_METHOD_TO(ExchangeController::memberOrders, "/api/v1/orders",
                  drogon::Get);
    ADD_METHOD_TO(ExchangeController::placeOrder, "/api/v1/orders",
                  drogon::Post);
    ADD_METHOD_TO(ExchangeController::cancelOrder, "/api/v1/orders/{id}",
                  drogon::Delete);
    ADD_METHOD_TO(ExchangeController::placeTreasuryOrder,
                  "/api/v1/markets/{id}/treasury-orders", drogon::Post);
    ADD_METHOD_TO(ExchangeController::allocateHoldings,
                  "/api/v1/markets/{id}/allocations", drogon::Post);
    ADD_METHOD_TO(ExchangeController::tradeDetail, "/api/v1/trades/{id}",
                  drogon::Get);
    METHOD_LIST_END

    void listMarkets(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void marketBook(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void marketTrades(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void marketHoldings(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void memberOrders(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void placeOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void placeTreasuryOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void allocateHoldings(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void tradeDetail(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
