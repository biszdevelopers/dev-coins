#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class AtlasController : public drogon::HttpController<AtlasController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AtlasController::overview, "/api/v1/atlas", drogon::Get);
    ADD_METHOD_TO(AtlasController::completeChapter,
                  "/api/v1/atlas/chapters/{code}/complete",
                  drogon::Post);
    ADD_METHOD_TO(AtlasController::listChallenges,
                  "/api/v1/atlas/challenges",
                  drogon::Get);
    ADD_METHOD_TO(AtlasController::submitChallenge,
                  "/api/v1/atlas/challenges/{code}/submissions",
                  drogon::Post);
    ADD_METHOD_TO(AtlasController::listSubmissions,
                  "/api/v1/atlas/submissions",
                  drogon::Get);
    ADD_METHOD_TO(AtlasController::reviewSubmission,
                  "/api/v1/atlas/submissions/{id}/review",
                  drogon::Post);
    METHOD_LIST_END

    void overview(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void completeChapter(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listChallenges(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void submitChallenge(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listSubmissions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void reviewSubmission(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
