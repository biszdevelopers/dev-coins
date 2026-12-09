#include "web/controllers/ProfileController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/profile/ProfileService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void ProfileController::me(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ProfileService::me(context));
                     }));
}

void ProfileController::update(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ProfileService::update(
                                 context, jsonBody(request)));
                     }));
}

void ProfileController::member(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ProfileService::profile(
                                 context, pathParameter(request, "username")));
                     }));
}

void ProfileController::leaderboard(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ProfileService::leaderboard(context));
                     }));
}

void ProfileController::awardMastery(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ProfileService::awardMastery(
                                 context, jsonBody(request)),
                             201);
                     }));
}

}  // namespace dcms::web
