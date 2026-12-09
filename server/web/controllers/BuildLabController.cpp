#include "web/controllers/BuildLabController.h"

#include "application/game/BuildLabService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void BuildLabController::cards(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext&) {
                         return jsonResponse(application::BuildLabService::cards());
                     }));
}

void BuildLabController::scenarios(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::scenarios(context));
                     }));
}

void BuildLabController::scenario(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(application::BuildLabService::scenario(
                             context, pathParameter(request, "code")));
                     }));
}

void BuildLabController::decks(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::decks(context));
                     }));
}

void BuildLabController::createDeck(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BuildLabService::createDeck(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void BuildLabController::sessions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::sessions(context));
                     }));
}

void BuildLabController::startSession(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BuildLabService::startSession(
                                 context,
                                 requireIdempotencyKey(request),
                                 jsonBody(request)),
                             201);
                     }));
}

void BuildLabController::sessionState(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::sessionState(
                                 context, pathParameter(request, "id")));
                     }));
}

void BuildLabController::joinSession(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::joinSession(
                                 context, pathParameter(request, "id")));
                     }));
}

void BuildLabController::startLobby(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::startLobby(
                                 context, pathParameter(request, "id")));
                     }));
}

void BuildLabController::playCard(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(
                             application::BuildLabService::playCard(
                                 context,
                                 pathParameter(request, "id"),
                                 requireIdempotencyKey(request),
                                 requireString(body, "card_code", 60),
                                 optionalString(body, "target_id")));
                     }));
}

void BuildLabController::endTurn(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::endTurn(
                                 context,
                                 pathParameter(request, "id"),
                                 requireIdempotencyKey(request)));
                     }));
}

void BuildLabController::abandon(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::abandon(
                                 context, pathParameter(request, "id")));
                     }));
}

void BuildLabController::replay(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::replay(
                                 context, pathParameter(request, "id")));
                     }));
}

void BuildLabController::authoringScenarios(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::authoringScenarios(
                                 context));
                     }));
}

void BuildLabController::saveScenario(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BuildLabService::saveScenario(
                                 context, jsonBody(request), ""),
                             201);
                     }));
}

void BuildLabController::updateScenario(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::BuildLabService::saveScenario(
                                 context,
                                 jsonBody(request),
                                 pathParameter(request, "code")));
                     }));
}

void BuildLabController::publishScenario(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::publishScenario(
                                 context, pathParameter(request, "code")));
                     }));
}

void BuildLabController::checkpoints(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::BuildLabService::checkpoints(
                                 context, pathParameter(request, "id")));
                     }));
}

}  // namespace dcms::web
