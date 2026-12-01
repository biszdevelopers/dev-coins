#include "web/controllers/ExchangeController.h"

#include "application/exchange/ExchangeService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void ExchangeController::listMarkets(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [](const application::AuthContext& auth) {
            return web::jsonResponse(
                application::ExchangeService::listMarkets(auth));
        }));
}

void ExchangeController::marketBook(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [request](const application::AuthContext& auth) {
            const std::string marketId = web::pathParameter(request, "id");
            return web::jsonResponse(
                application::ExchangeService::marketBook(auth, marketId));
        }));
}

void ExchangeController::marketTrades(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [request](const application::AuthContext& auth) {
            const std::string marketId = web::pathParameter(request, "id");
            return web::jsonResponse(
                application::ExchangeService::marketTrades(
                    auth, marketId, web::limitParameter(request)));
        }));
}

void ExchangeController::marketHoldings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [request](const application::AuthContext& auth) {
            const std::string marketId = web::pathParameter(request, "id");
            return web::jsonResponse(
                application::ExchangeService::marketHoldings(auth, marketId));
        }));
}

void ExchangeController::memberOrders(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [](const application::AuthContext& auth) {
            return web::jsonResponse(
                application::ExchangeService::memberOrders(auth));
        }));
}

void ExchangeController::placeOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        true,
        [request](const application::AuthContext& auth) {
            web::requireJsonContentType(request);
            const Json::Value body = web::jsonBody(request);
            const std::string idempotencyKey =
                web::requireIdempotencyKey(request);
            return web::jsonResponse(
                application::ExchangeService::placeOrder(
                    auth, body, idempotencyKey),
                201);
        }));
}

void ExchangeController::cancelOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        true,
        [request](const application::AuthContext& auth) {
            const std::string orderId = web::pathParameter(request, "id");
            return web::jsonResponse(
                application::ExchangeService::cancelOrder(auth, orderId));
        }));
}

void ExchangeController::placeTreasuryOrder(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        true,
        [request](const application::AuthContext& auth) {
            web::requireRole(auth, "DMC_MEMBER");
            web::requireVerifiedMfa(auth);
            web::requireJsonContentType(request);
            const std::string marketId = web::pathParameter(request, "id");
            const Json::Value body = web::jsonBody(request);
            return web::jsonResponse(
                application::ExchangeService::placeTreasuryOrder(
                    auth, marketId, body, web::requireIdempotencyKey(request)),
                201);
        }));
}

void ExchangeController::allocateHoldings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        true,
        [request](const application::AuthContext& auth) {
            web::requireRole(auth, "DMC_MEMBER");
            web::requireVerifiedMfa(auth);
            web::requireJsonContentType(request);
            const std::string marketId = web::pathParameter(request, "id");
            const Json::Value body = web::jsonBody(request);
            return web::jsonResponse(
                application::ExchangeService::allocateHoldings(
                    auth, marketId, body, web::requireIdempotencyKey(request)));
        }));
}

void ExchangeController::tradeDetail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(web::guarded(
        request,
        false,
        [request](const application::AuthContext& auth) {
            const std::string tradeId = web::pathParameter(request, "id");
            return web::jsonResponse(
                application::ExchangeService::tradeDetail(auth, tradeId));
        }));
}

}  // namespace dcms::web
