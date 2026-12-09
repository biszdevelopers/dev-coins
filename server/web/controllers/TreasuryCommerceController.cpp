#include "web/controllers/TreasuryCommerceController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/treasury/TreasuryCommerceService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{
namespace
{
Json::Value optionalBody(const drogon::HttpRequestPtr& request)
{
    if (request->body().empty())
        return Json::Value(Json::objectValue);
    requireJsonContentType(request);
    return jsonBody(request);
}
}  // namespace

void TreasuryCommerceController::budget(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::budget(context));
                     }));
}

void TreasuryCommerceController::listSuppliers(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::listSuppliers(
                                 context));
                     }));
}

void TreasuryCommerceController::createSupplier(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::createSupplier(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void TreasuryCommerceController::listProcurement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::listProcurement(
                                 context,
                                 optionalQuery(request, "status"),
                                 limitParameter(request, 100)));
                     }));
}

void TreasuryCommerceController::createProcurement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::createProcurement(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void TreasuryCommerceController::procurementDetail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::procurementDetail(
                                 context, pathParameter(request, "id")));
                     }));
}

void TreasuryCommerceController::approveProcurement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::approveProcurement(
                                 context,
                                 pathParameter(request, "id"),
                                 optionalBody(request)));
                     }));
}

void TreasuryCommerceController::markOrdered(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::markOrdered(
                                 context, pathParameter(request, "id")));
                     }));
}

void TreasuryCommerceController::receiveProcurement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::receiveProcurement(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void TreasuryCommerceController::cancelProcurement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::cancelProcurement(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void TreasuryCommerceController::listRequests(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::listRequests(
                                 context,
                                 optionalQuery(request, "status"),
                                 limitParameter(request, 100)));
                     }));
}

void TreasuryCommerceController::createRequest(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::createRequest(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void TreasuryCommerceController::decideRequest(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::decideRequest(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void TreasuryCommerceController::listShopItems(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::listShopItems(
                                 context));
                     }));
}

void TreasuryCommerceController::createShopItem(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::createShopItem(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void TreasuryCommerceController::withdrawShopItem(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::withdrawShopItem(
                                 context, pathParameter(request, "id")));
                     }));
}

void TreasuryCommerceController::listOrders(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::listOrders(
                                 context, limitParameter(request, 100)));
                     }));
}

void TreasuryCommerceController::createOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::createOrder(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request),
                                 requireIdempotencyKey(request)),
                             201);
                     }));
}

void TreasuryCommerceController::confirmDelivery(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::confirmDelivery(
                                 context,
                                 pathParameter(request, "id"),
                                 optionalBody(request)));
                     }));
}

void TreasuryCommerceController::cancelOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::TreasuryCommerceService::cancelOrder(
                                 context, pathParameter(request, "id")));
                     }));
}

void TreasuryCommerceController::disputeOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::disputeOrder(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void TreasuryCommerceController::resolveDispute(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::TreasuryCommerceService::resolveDispute(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
