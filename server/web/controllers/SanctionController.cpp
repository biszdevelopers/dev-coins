#include "web/controllers/SanctionController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/sanction/SanctionService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void SanctionController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::SanctionService::list(context));
                     }));
}

void SanctionController::propose(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::SanctionService::propose(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void SanctionController::approve(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::SanctionService::approve(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void SanctionController::reject(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::SanctionService::reject(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void SanctionController::appeal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::SanctionService::appeal(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void SanctionController::decideAppeal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::SanctionService::decideAppeal(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
