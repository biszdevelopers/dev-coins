#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class PrintController : public drogon::HttpController<PrintController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PrintController::listEditions, "/api/v1/print/editions",
                  drogon::Get);
    ADD_METHOD_TO(PrintController::createEdition, "/api/v1/print/editions",
                  drogon::Post);
    ADD_METHOD_TO(PrintController::setEditionStatus,
                  "/api/v1/print/editions/{id}/status", drogon::Post);
    ADD_METHOD_TO(PrintController::listOrders, "/api/v1/print/orders",
                  drogon::Get);
    ADD_METHOD_TO(PrintController::createOrder,
                  "/api/v1/print/editions/{id}/orders", drogon::Post);
    ADD_METHOD_TO(PrintController::approveOrder,
                  "/api/v1/print/orders/{id}/approve", drogon::Post);
    ADD_METHOD_TO(PrintController::startBatch,
                  "/api/v1/print/orders/{id}/batch", drogon::Post);
    ADD_METHOD_TO(PrintController::markReady,
                  "/api/v1/print/orders/{id}/ready", drogon::Post);
    ADD_METHOD_TO(PrintController::markDelivered,
                  "/api/v1/print/orders/{id}/deliver", drogon::Post);
    ADD_METHOD_TO(PrintController::setShipment,
                  "/api/v1/print/orders/{id}/shipment", drogon::Post);
    ADD_METHOD_TO(PrintController::exportBatch,
                  "/api/v1/print/batches/{batch}/export", drogon::Get);
    ADD_METHOD_TO(PrintController::cancelOrder,
                  "/api/v1/print/orders/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(PrintController::requestReprint,
                  "/api/v1/print/orders/{id}/reprint", drogon::Post);
    ADD_METHOD_TO(PrintController::resolveDefect,
                  "/api/v1/print/orders/{id}/resolve", drogon::Post);
    METHOD_LIST_END

    void listEditions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createEdition(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void setEditionStatus(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listOrders(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void approveOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void startBatch(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void markReady(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void markDelivered(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void setShipment(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void exportBatch(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelOrder(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void requestReprint(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void resolveDefect(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
