#include "web/controllers/CardMarketController.h"

#include "application/archive/CardMarketService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void CardMarketController::listings(const drogon::HttpRequestPtr& request,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::CardMarketService::listings(
                             context, optionalQuery(request, "rarity"),
                             optionalQuery(request, "collection"), limitParameter(request, 50),
                             offsetParameter(request)));
                     }));
}

void CardMarketController::myListings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(
        guarded(request, false, [&](const application::AuthContext& context)
                { return jsonResponse(application::CardMarketService::myListings(context)); }));
}

void CardMarketController::listCard(const drogon::HttpRequestPtr& request,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::CardMarketService::listCard(
                             context, requireIdempotencyKey(request),
                             requireString(body, "instance_id", 64),
                             requireInt64(body, "price_xp", 1)));
                     }));
}

void CardMarketController::cancelListing(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::CardMarketService::cancelListing(
                             context, pathParameter(request, "id")));
                     }));
}

void CardMarketController::buyListing(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(
        guarded(request, true,
                [&](const application::AuthContext& context)
                {
                    return jsonResponse(application::CardMarketService::buyListing(
                        context, requireIdempotencyKey(request), pathParameter(request, "id")));
                }));
}

void CardMarketController::offers(const drogon::HttpRequestPtr& request,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::CardMarketService::offers(context)); }));
}

void CardMarketController::makeOffer(const drogon::HttpRequestPtr& request,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::CardMarketService::makeOffer(
                             context, requireIdempotencyKey(request),
                             requireString(body, "instance_id", 64),
                             requireInt64(body, "price_xp", 1)));
                     }));
}

void CardMarketController::respondOffer(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::CardMarketService::respondOffer(
                             context, requireIdempotencyKey(request), pathParameter(request, "id"),
                             requireString(body, "action", 20),
                             optionalInt64(body, "counter_price_xp", 0)));
                     }));
}

void CardMarketController::swaps(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::CardMarketService::swaps(context)); }));
}

void CardMarketController::proposeSwap(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::CardMarketService::proposeSwap(
                             context, requireIdempotencyKey(request),
                             requireString(body, "offered_instance_id", 64),
                             requireString(body, "requested_instance_id", 64)));
                     }));
}

void CardMarketController::respondSwap(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::CardMarketService::respondSwap(
                             context, requireIdempotencyKey(request), pathParameter(request, "id"),
                             requireString(body, "action", 20)));
                     }));
}

void CardMarketController::sales(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::CardMarketService::sales(
                             context, limitParameter(request, 50), offsetParameter(request)));
                     }));
}

} // namespace dcms::web
