#include "web/controllers/CommunityObjectiveController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/community/CommunityObjectiveService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void CommunityObjectiveController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::CommunityObjectiveService::list(
                                 context));
                     }));
}

void CommunityObjectiveController::create(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::CommunityObjectiveService::create(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void CommunityObjectiveController::cancel(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::CommunityObjectiveService::cancel(
                                 context, pathParameter(request, "id")));
                     }));
}

void CommunityObjectiveController::settle(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::CommunityObjectiveService::settle(
                                 context, pathParameter(request, "id")));
                     }));
}

}  // namespace dcms::web
