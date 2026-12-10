#include "web/controllers/ServiceMarketplaceController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/service/ServiceMarketplaceService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void ServiceMarketplaceController::listings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ServiceMarketplaceService::listings(
                                 context));
                     }));
}

void ServiceMarketplaceController::createListing(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::createListing(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void ServiceMarketplaceController::cancelListing(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::cancelListing(
                                 context, pathParameter(request, "id")));
                     }));
}

void ServiceMarketplaceController::openOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::openOrder(
                                 context, pathParameter(request, "id")),
                             201);
                     }));
}

void ServiceMarketplaceController::orders(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ServiceMarketplaceService::orders(
                                 context));
                     }));
}

void ServiceMarketplaceController::deliver(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::deliver(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void ServiceMarketplaceController::complete(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::complete(
                                 context, pathParameter(request, "id")));
                     }));
}

void ServiceMarketplaceController::dispute(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::dispute(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void ServiceMarketplaceController::resolve(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ServiceMarketplaceService::resolve(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
