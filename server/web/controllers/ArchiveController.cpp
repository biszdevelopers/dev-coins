#include "web/controllers/ArchiveController.h"

#include "application/archive/ArchiveService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void ArchiveController::overview(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::ArchiveService::overview(context)); }));
}

void ArchiveController::collections(const drogon::HttpRequestPtr& request,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::ArchiveService::collections(context)); }));
}

void ArchiveController::catalog(const drogon::HttpRequestPtr& request,
                                std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::ArchiveService::catalog(
                             context, optionalQuery(request, "collection"),
                             optionalQuery(request, "rarity"), optionalQuery(request, "search"),
                             optionalQuery(request, "ownership", "all"),
                             optionalQuery(request, "scope", "ordinary"),
                             limitParameter(request, 60), offsetParameter(request)));
                     }));
}

void ArchiveController::cardDetail(const drogon::HttpRequestPtr& request,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::ArchiveService::cardDetail(
                             context, pathParameter(request, "id")));
                     }));
}

void ArchiveController::binder(const drogon::HttpRequestPtr& request,
                               std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::ArchiveService::binder(
                             context, limitParameter(request, 60), offsetParameter(request)));
                     }));
}

void ArchiveController::pull(const drogon::HttpRequestPtr& request,
                             std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::ArchiveService::pull(
                             context, requireIdempotencyKey(request),
                             static_cast<int>(requireInt64(body, "batch_size", 1))));
                     }));
}

void ArchiveController::purchase(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(
        guarded(request, true,
                [&](const application::AuthContext& context)
                {
                    return jsonResponse(application::ArchiveService::purchase(
                        context, requireIdempotencyKey(request), pathParameter(request, "id")));
                }));
}

void ArchiveController::dismantle(const drogon::HttpRequestPtr& request,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(
        guarded(request, true,
                [&](const application::AuthContext& context)
                {
                    return jsonResponse(application::ArchiveService::dismantle(
                        context, requireIdempotencyKey(request), pathParameter(request, "id")));
                }));
}

void ArchiveController::craft(const drogon::HttpRequestPtr& request,
                              std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::ArchiveService::craft(
                             context, requireIdempotencyKey(request),
                             requireString(body, "card_definition_id", 64)));
                     }));
}

void ArchiveController::vouchers(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::ArchiveService::vouchers(context)); }));
}

void ArchiveController::redeemVoucher(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::ArchiveService::redeemVoucher(
                             context, requireIdempotencyKey(request), pathParameter(request, "id"),
                             requireString(body, "card_definition_id", 64)));
                     }));
}

void ArchiveController::customize(const drogon::HttpRequestPtr& request,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::ArchiveService::customize(
                             context, requireIdempotencyKey(request), pathParameter(request, "id"),
                             requireString(body, "treatment", 40),
                             optionalString(body, "inscription")));
                     }));
}

void ArchiveController::wishlist(const drogon::HttpRequestPtr& request,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         if (!body.isMember("wanted") || !body["wanted"].isBool())
                             throw ApiError(400, "MISSING_FIELD", "wanted is required");
                         return jsonResponse(application::ArchiveService::wishlist(
                             context, requireString(body, "card_definition_id", 64),
                             body["wanted"].asBool()));
                     }));
}

void ArchiveController::scratch(const drogon::HttpRequestPtr& request,
                                std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::ArchiveService::scratch(context)); }));
}

void ArchiveController::revealScratch(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::ArchiveService::revealScratch(
                             context, pathParameter(request, "id")));
                     }));
}

void ArchiveController::achievements(const drogon::HttpRequestPtr& request,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context)
                     { return jsonResponse(application::ArchiveService::achievements(context)); }));
}

void ArchiveController::grantAchievement(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::ArchiveService::grantAchievement(
                             context, requireString(body, "username", 64),
                             pathParameter(request, "code"),
                             requireString(body, "evidence", 2000)));
                     }));
}

} // namespace dcms::web
