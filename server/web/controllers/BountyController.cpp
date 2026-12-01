#include "web/controllers/BountyController.h"

#include "application/auth/AuthContext.h"
#include "application/bounty/BountyService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void BountyController::listBounties(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::listBounties(
                                 context,
                                 optionalQuery(request, "status"),
                                 limitParameter(request),
                                 offsetParameter(request)));
                     }));
}

void BountyController::createBounty(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::BountyService::createBounty(
                                 context, body),
                             201);
                     }));
}

void BountyController::bountyDetail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::bountyDetail(
                                 context, pathParameter(request, "id")));
                     }));
}

void BountyController::claimBounty(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::claimBounty(
                                 context, pathParameter(request, "id")));
                     }));
}

void BountyController::createSubmission(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::BountyService::createSubmission(
                                 context,
                                 pathParameter(request, "id"),
                                 body),
                             201);
                     }));
}

void BountyController::reviewSubmission(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::BountyService::reviewSubmission(
                                 context,
                                 pathParameter(request, "id"),
                                 body));
                     }));
}

void BountyController::listRewards(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::listRewards(
                                 context,
                                 limitParameter(request),
                                 offsetParameter(request)));
                     }));
}

}  // namespace dcms::web
