#include "web/controllers/DefenceController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/bounty/DefenceService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void DefenceController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::DefenceService::list(context));
                     }));
}

void DefenceController::schedule(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DefenceService::schedule(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)),
                             201);
                     }));
}

void DefenceController::ask(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DefenceService::ask(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)),
                             201);
                     }));
}

void DefenceController::respond(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DefenceService::respond(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void DefenceController::complete(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DefenceService::complete(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void DefenceController::decline(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DefenceService::decline(
                                 context, pathParameter(request, "id")));
                     }));
}

}  // namespace dcms::web
