#include "web/controllers/ContentProposalController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/content/ContentProposalService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void ContentProposalController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::ContentProposalService::list(context));
                     }));
}

void ContentProposalController::create(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ContentProposalService::create(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void ContentProposalController::review(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::ContentProposalService::review(
                                 context, pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
