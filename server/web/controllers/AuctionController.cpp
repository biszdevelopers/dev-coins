#include "web/controllers/AuctionController.h"

#include "application/treasury/AuctionService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AuctionController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context) {
        return jsonResponse(application::listAuctions(context,
                                                      optionalQuery(request,
                                                                    "status"),
                                                      limitParameter(request),
                                                      offsetParameter(request)));
    }));
}

void AuctionController::detail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context) {
        return jsonResponse(
            application::getAuction(context, pathParameter(request, "id")));
    }));
}

void AuctionController::create(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireRole(context, "DMC_MEMBER");
        requireVerifiedMfa(context);
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);

        application::AuctionCreateInput input;
        input.assetId = requireString(body, "asset_id", 36);
        input.reservePrice = requireInt64(body, "reserve_price", 1);
        input.minIncrement = optionalInt64(body, "min_increment", 1);
        input.endsAt = requireString(body, "ends_at", 64);

        return jsonResponse(
            application::createAuction(
                context, input, requireIdempotencyKey(request)),
            201);
    }));
}

void AuctionController::bids(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        const auto amount = requireInt64(body, "amount", 1);

        return jsonResponse(application::placeBid(
            context,
            pathParameter(request, "id"),
            amount,
            requireIdempotencyKey(request)));
    }));
}

void AuctionController::close(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireAnyRole(context, {"DMC_MEMBER", "MARKET_ADMIN"});
        requireVerifiedMfa(context);
        return jsonResponse(
            application::closeAuction(context, pathParameter(request, "id")));
    }));
}

void AuctionController::confirm(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        return jsonResponse(application::confirmReceipt(
            context, pathParameter(request, "id")));
    }));
}

void AuctionController::dispute(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        return jsonResponse(application::openDispute(
            context,
            pathParameter(request, "id"),
            requireString(body, "reason", 4000)));
    }));
}

void AuctionController::resolveDispute(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireAnyRole(context, {"ADMIN", "DMC_MEMBER"});
        requireVerifiedMfa(context);
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        return jsonResponse(application::resolveDispute(
            context,
            pathParameter(request, "id"),
            requireString(body, "resolution", 50),
            requireString(body, "notes", 4000)));
    }));
}

}  // namespace dcms::web
