#include "web/controllers/DeadlineSuspensionController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>

#include "application/governance/DeadlineSuspensionService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void DeadlineSuspensionController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::DeadlineSuspensionService::list(
                                 context));
                     }));
}

void DeadlineSuspensionController::create(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::DeadlineSuspensionService::create(
                                 context, jsonBody(request)),
                             201);
                     }));
}

}  // namespace dcms::web
