#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AiSubsidyController : public drogon::HttpController<AiSubsidyController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AiSubsidyController::models, "/api/v1/ai/models",
                  drogon::Get);
    ADD_METHOD_TO(AiSubsidyController::eligibility, "/api/v1/ai/eligibility",
                  drogon::Get);
    ADD_METHOD_TO(AiSubsidyController::createModel, "/api/v1/ai/models",
                  drogon::Post);
    ADD_METHOD_TO(AiSubsidyController::claims, "/api/v1/ai/claims",
                  drogon::Get);
    ADD_METHOD_TO(AiSubsidyController::claim, "/api/v1/ai/claims/{id}",
                  drogon::Get);
    ADD_METHOD_TO(AiSubsidyController::createClaim, "/api/v1/ai/claims",
                  drogon::Post);
    ADD_METHOD_TO(AiSubsidyController::reviewClaim,
                  "/api/v1/ai/claims/{id}/review", drogon::Post);
    ADD_METHOD_TO(AiSubsidyController::cancelClaim,
                  "/api/v1/ai/claims/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(AiSubsidyController::appeals, "/api/v1/ai/appeals",
                  drogon::Get);
    ADD_METHOD_TO(AiSubsidyController::createAppeal,
                  "/api/v1/ai/claims/{id}/appeals", drogon::Post);
    ADD_METHOD_TO(AiSubsidyController::decideAppeal,
                  "/api/v1/ai/appeals/{id}/decide", drogon::Post);
    METHOD_LIST_END

    void models(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void eligibility(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createModel(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void claims(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void claim(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createClaim(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void reviewClaim(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelClaim(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void appeals(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createAppeal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decideAppeal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
