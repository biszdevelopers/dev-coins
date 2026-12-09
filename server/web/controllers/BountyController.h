#pragma once

#include <drogon/HttpController.h>
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>

#include <functional>

namespace dcms::web {

class BountyController : public drogon::HttpController<BountyController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(BountyController::listBounties,
                  "/api/v1/bounties",
                  drogon::Get);
    ADD_METHOD_TO(BountyController::createBounty,
                  "/api/v1/bounties",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::bountyDetail,
                  "/api/v1/bounties/{id}",
                  drogon::Get);
    ADD_METHOD_TO(BountyController::claimBounty,
                  "/api/v1/bounties/{id}/claim",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::bountyTeam,
                  "/api/v1/bounties/{id}/team",
                  drogon::Get);
    ADD_METHOD_TO(BountyController::joinTeam,
                  "/api/v1/bounties/{id}/team/join",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::approveTeamMember,
                  "/api/v1/bounties/{id}/team/{memberId}/approve",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::rejectTeamMember,
                  "/api/v1/bounties/{id}/team/{memberId}/reject",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::setTeamShares,
                  "/api/v1/bounties/{id}/team/shares",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::consentTeamAllocation,
                  "/api/v1/bounties/{id}/team/consent",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::leaveTeam,
                  "/api/v1/bounties/{id}/team/leave",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::createSubmission,
                  "/api/v1/bounties/{id}/submissions",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::reviewSubmission,
                  "/api/v1/submissions/{id}/reviews",
                  drogon::Post);
    ADD_METHOD_TO(BountyController::listRewards,
                  "/api/v1/rewards",
                  drogon::Get);
    METHOD_LIST_END

    void listBounties(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createBounty(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void bountyDetail(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void claimBounty(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void bountyTeam(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void joinTeam(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void approveTeamMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void rejectTeamMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void setTeamShares(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void consentTeamAllocation(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void leaveTeam(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createSubmission(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void reviewSubmission(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listRewards(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
