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

void BountyController::bountyTeam(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::bountyTeam(
                                 context, pathParameter(request, "id")));
                     }));
}

void BountyController::joinTeam(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::joinBountyTeam(
                                 context, pathParameter(request, "id")));
                     }));
}

void BountyController::approveTeamMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BountyService::approveTeamMember(
                                 context,
                                 pathParameter(request, "id"),
                                 requireString(jsonBody(request),
                                               "member_id",
                                               36)));
                     }));
}

void BountyController::rejectTeamMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BountyService::rejectTeamMember(
                                 context,
                                 pathParameter(request, "id"),
                                 requireString(jsonBody(request),
                                               "member_id",
                                               36)));
                     }));
}

void BountyController::setTeamShares(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::BountyService::setTeamShares(
                                 context,
                                 pathParameter(request, "id"),
                                 body));
                     }));
}

void BountyController::consentTeamAllocation(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::consentTeamAllocation(
                                 context, pathParameter(request, "id")));
                     }));
}

void BountyController::leaveTeam(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BountyService::leaveBountyTeam(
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
