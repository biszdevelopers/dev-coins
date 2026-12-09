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
    ADD_METHOD_TO(AtlasController::authoring, "/api/v1/atlas/admin",
                  drogon::Get);
    ADD_METHOD_TO(AtlasController::saveRegion,
                  "/api/v1/atlas/admin/regions", drogon::Post);
    ADD_METHOD_TO(AtlasController::saveChallenge,
                  "/api/v1/atlas/admin/challenges", drogon::Post);
    ADD_METHOD_TO(AtlasController::saveChapter,
                  "/api/v1/atlas/admin/chapters", drogon::Post);
    ADD_METHOD_TO(AtlasController::publishRegion,
                  "/api/v1/atlas/admin/regions/{code}/publish", drogon::Post);
    ADD_METHOD_TO(AtlasController::publishChallenge,
                  "/api/v1/atlas/admin/challenges/{code}/publish", drogon::Post);
    ADD_METHOD_TO(AtlasController::publishChapter,
                  "/api/v1/atlas/admin/chapters/{code}/publish", drogon::Post);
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
    void authoring(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void saveRegion(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void saveChallenge(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void saveChapter(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void publishRegion(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void publishChallenge(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void publishChapter(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
