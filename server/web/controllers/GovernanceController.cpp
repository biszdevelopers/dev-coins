#include "web/controllers/GovernanceController.h"

#include "application/auth/AuthContext.h"
#include "application/governance/GovernanceService.h"
#include "web/HttpSupport.h"

namespace dcms::web {
namespace {

Json::Value optionalJsonBody(const drogon::HttpRequestPtr& request)
{
    if (request->body().empty())
        return Json::Value(Json::objectValue);
    requireJsonContentType(request);
    return jsonBody(request);
}

}  // namespace

void GovernanceController::listProposals(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::GovernanceService::listProposals(
                                 context,
                                 optionalQuery(request, "status"),
                                 limitParameter(request),
                                 offsetParameter(request)));
                     }));
}

void GovernanceController::createProposal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::GovernanceService::createProposal(
                                 context, body),
                             201);
                     }));
}

void GovernanceController::proposalDetail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::GovernanceService::proposalDetail(
                                 context, pathParameter(request, "id")));
                     }));
}

void GovernanceController::castVote(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::GovernanceService::castVote(
                                 context,
                                 pathParameter(request, "id"),
                                 body));
                     }));
}

void GovernanceController::cancelProposal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         const Json::Value body = optionalJsonBody(request);
                         return jsonResponse(
                             application::GovernanceService::cancelProposal(
                                 context,
                                 pathParameter(request, "id"),
                                 body));
                     }));
}

void GovernanceController::thresholds(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::GovernanceService::thresholds(
                                 context));
                     }));
}

}  // namespace dcms::web
