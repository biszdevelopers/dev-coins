#include "web/controllers/AssetLifecycleController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/treasury/AssetLifecycleService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void AssetLifecycleController::events(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AssetLifecycleService::events(
                                 context, pathParameter(request, "id")));
                     }));
}

void AssetLifecycleController::recordEvent(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AssetLifecycleService::recordEvent(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)),
                             201);
                     }));
}

void AssetLifecycleController::disposals(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AssetLifecycleService::disposals(
                                 context));
                     }));
}

void AssetLifecycleController::proposeDisposal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AssetLifecycleService::proposeDisposal(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)),
                             201);
                     }));
}

void AssetLifecycleController::decideDisposal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AssetLifecycleService::decideDisposal(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
