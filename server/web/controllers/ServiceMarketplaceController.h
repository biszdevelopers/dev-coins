#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class ServiceMarketplaceController
    : public drogon::HttpController<ServiceMarketplaceController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ServiceMarketplaceController::listings,
                  "/api/v1/services/listings", drogon::Get);
    ADD_METHOD_TO(ServiceMarketplaceController::createListing,
                  "/api/v1/services/listings", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::cancelListing,
                  "/api/v1/services/listings/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::openOrder,
                  "/api/v1/services/listings/{id}/orders", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::orders,
                  "/api/v1/services/orders", drogon::Get);
    ADD_METHOD_TO(ServiceMarketplaceController::deliver,
                  "/api/v1/services/orders/{id}/deliver", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::complete,
                  "/api/v1/services/orders/{id}/complete", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::dispute,
                  "/api/v1/services/orders/{id}/dispute", drogon::Post);
    ADD_METHOD_TO(ServiceMarketplaceController::resolve,
                  "/api/v1/services/orders/{id}/resolve", drogon::Post);
    METHOD_LIST_END

    void listings(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createListing(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelListing(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void openOrder(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void orders(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void deliver(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void complete(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void dispute(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void resolve(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
