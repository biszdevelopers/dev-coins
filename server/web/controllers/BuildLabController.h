#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class BuildLabController : public drogon::HttpController<BuildLabController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(BuildLabController::cards, "/api/v1/build-lab/cards",
                  drogon::Get);
    ADD_METHOD_TO(BuildLabController::scenarios, "/api/v1/build-lab/scenarios",
                  drogon::Get);
    ADD_METHOD_TO(BuildLabController::scenario,
                  "/api/v1/build-lab/scenarios/{code}", drogon::Get);
    ADD_METHOD_TO(BuildLabController::decks, "/api/v1/build-lab/decks",
                  drogon::Get);
    ADD_METHOD_TO(BuildLabController::createDeck, "/api/v1/build-lab/decks",
                  drogon::Post);
    ADD_METHOD_TO(BuildLabController::sessions, "/api/v1/build-lab/sessions",
                  drogon::Get);
    ADD_METHOD_TO(BuildLabController::startSession,
                  "/api/v1/build-lab/sessions", drogon::Post);
    ADD_METHOD_TO(BuildLabController::sessionState,
                  "/api/v1/build-lab/sessions/{id}", drogon::Get);
    ADD_METHOD_TO(BuildLabController::joinSession,
                  "/api/v1/build-lab/sessions/{id}/join", drogon::Post);
    ADD_METHOD_TO(BuildLabController::startLobby,
                  "/api/v1/build-lab/sessions/{id}/start", drogon::Post);
    ADD_METHOD_TO(BuildLabController::playCard,
                  "/api/v1/build-lab/sessions/{id}/actions", drogon::Post);
    ADD_METHOD_TO(BuildLabController::endTurn,
                  "/api/v1/build-lab/sessions/{id}/end-turn", drogon::Post);
    ADD_METHOD_TO(BuildLabController::abandon,
                  "/api/v1/build-lab/sessions/{id}/abandon", drogon::Post);
    ADD_METHOD_TO(BuildLabController::replay,
                  "/api/v1/build-lab/sessions/{id}/replay", drogon::Get);
    ADD_METHOD_TO(BuildLabController::authoringScenarios,
                  "/api/v1/build-lab/admin/scenarios", drogon::Get);
    ADD_METHOD_TO(BuildLabController::saveScenario,
                  "/api/v1/build-lab/admin/scenarios", drogon::Post);
    ADD_METHOD_TO(BuildLabController::updateScenario,
                  "/api/v1/build-lab/admin/scenarios/{code}", drogon::Put);
    ADD_METHOD_TO(BuildLabController::publishScenario,
                  "/api/v1/build-lab/admin/scenarios/{code}/publish",
                  drogon::Post);
    ADD_METHOD_TO(BuildLabController::checkpoints,
                  "/api/v1/build-lab/sessions/{id}/checkpoints", drogon::Get);
    METHOD_LIST_END

    void cards(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void scenarios(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void scenario(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decks(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createDeck(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void sessions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void startSession(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void sessionState(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void joinSession(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void startLobby(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void playCard(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void endTurn(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void abandon(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void replay(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void authoringScenarios(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void saveScenario(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void updateScenario(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void publishScenario(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void checkpoints(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
