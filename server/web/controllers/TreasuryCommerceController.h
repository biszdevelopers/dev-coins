#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class TreasuryCommerceController
    : public drogon::HttpController<TreasuryCommerceController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(TreasuryCommerceController::budget,
                  "/api/v1/treasury/budget", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::listSuppliers,
                  "/api/v1/treasury/suppliers", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::createSupplier,
                  "/api/v1/treasury/suppliers", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::listProcurement,
                  "/api/v1/treasury/procurement", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::createProcurement,
                  "/api/v1/treasury/procurement", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::procurementDetail,
                  "/api/v1/treasury/procurement/{id}", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::approveProcurement,
                  "/api/v1/treasury/procurement/{id}/approve", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::markOrdered,
                  "/api/v1/treasury/procurement/{id}/order", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::receiveProcurement,
                  "/api/v1/treasury/procurement/{id}/receive", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::cancelProcurement,
                  "/api/v1/treasury/procurement/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::listRequests,
                  "/api/v1/treasury/requests", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::createRequest,
                  "/api/v1/treasury/requests", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::decideRequest,
                  "/api/v1/treasury/requests/{id}/decide", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::listShopItems,
                  "/api/v1/shop/items", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::createShopItem,
                  "/api/v1/shop/items", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::withdrawShopItem,
                  "/api/v1/shop/items/{id}/withdraw", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::listOrders,
                  "/api/v1/shop/orders", drogon::Get);
    ADD_METHOD_TO(TreasuryCommerceController::createOrder,
                  "/api/v1/shop/items/{id}/orders", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::confirmDelivery,
                  "/api/v1/shop/orders/{id}/confirm", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::cancelOrder,
                  "/api/v1/shop/orders/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::disputeOrder,
                  "/api/v1/shop/orders/{id}/dispute", drogon::Post);
    ADD_METHOD_TO(TreasuryCommerceController::resolveDispute,
                  "/api/v1/shop/orders/{id}/resolve", drogon::Post);
    METHOD_LIST_END

    void budget(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listSuppliers(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createSupplier(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listProcurement(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createProcurement(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void procurementDetail(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void approveProcurement(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void markOrdered(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void receiveProcurement(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelProcurement(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listRequests(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createRequest(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decideRequest(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listShopItems(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createShopItem(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void withdrawShopItem(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listOrders(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void confirmDelivery(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void disputeOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void resolveDispute(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
