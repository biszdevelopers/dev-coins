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
