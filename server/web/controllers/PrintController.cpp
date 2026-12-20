#include "web/controllers/PrintController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/printing/PrintService.h"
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

void PrintController::listEditions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::listEditions(context));
                     }));
}

void PrintController::createEdition(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::createEdition(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void PrintController::setEditionStatus(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::setEditionStatus(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void PrintController::listOrders(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::listOrders(
                                 context, limitParameter(request, 100)));
                     }));
}

void PrintController::createOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::createOrder(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request),
                                 requireIdempotencyKey(request)),
                             201);
                     }));
}

void PrintController::approveOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::approveOrder(
                                 context, pathParameter(request, "id")));
                     }));
}

void PrintController::startBatch(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::startBatch(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void PrintController::markReady(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::markReady(
                                 context, pathParameter(request, "id")));
                     }));
}

void PrintController::markDelivered(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::markDelivered(
                                 context, pathParameter(request, "id"),
                                 optionalBody(request)));
                     }));
}

void PrintController::setShipment(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::setShipment(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void PrintController::exportBatch(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         const auto file =
                             application::PrintService::exportBatch(
                                 context, pathParameter(request, "batch"));
                         auto result = drogon::HttpResponse::newHttpResponse();
                         result->setStatusCode(drogon::k200OK);
                         result->setContentTypeString("text/csv; charset=utf-8");
                         result->addHeader(
                             "Content-Disposition",
                             contentDispositionHeader("attachment",
                                                      file.filename));
                         result->addHeader("X-Content-Type-Options", "nosniff");
                         result->setBody(file.csv);
                         return result;
                     }));
}

void PrintController::cancelOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::PrintService::cancelOrder(
                                 context, pathParameter(request, "id")));
                     }));
}

void PrintController::requestReprint(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::requestReprint(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void PrintController::resolveDefect(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::PrintService::resolveDefect(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
