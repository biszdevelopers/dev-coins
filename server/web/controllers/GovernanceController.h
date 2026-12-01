#pragma once

#include <drogon/HttpController.h>
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>

#include <functional>

namespace dcms::web {

class GovernanceController
    : public drogon::HttpController<GovernanceController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(GovernanceController::listProposals,
                  "/api/v1/governance/proposals",
                  drogon::Get);
    ADD_METHOD_TO(GovernanceController::createProposal,
                  "/api/v1/governance/proposals",
                  drogon::Post);
    ADD_METHOD_TO(GovernanceController::proposalDetail,
                  "/api/v1/governance/proposals/{id}",
                  drogon::Get);
    ADD_METHOD_TO(GovernanceController::castVote,
                  "/api/v1/governance/proposals/{id}/votes",
                  drogon::Post);
    ADD_METHOD_TO(GovernanceController::cancelProposal,
                  "/api/v1/governance/proposals/{id}/cancel",
                  drogon::Post);
    ADD_METHOD_TO(GovernanceController::thresholds,
                  "/api/v1/governance/thresholds",
                  drogon::Get);
    METHOD_LIST_END

    void listProposals(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createProposal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void proposalDetail(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void castVote(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelProposal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void thresholds(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
