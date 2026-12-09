#include "web/controllers/AtlasController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/atlas/AtlasService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void AtlasController::overview(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::overview(context));
        });
    callback(response);
}

void AtlasController::completeChapter(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::completeChapter(
                context, pathParameter(request, "code")));
        });
    callback(response);
}

void AtlasController::listChallenges(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(
                application::AtlasService::listChallenges(context));
        });
    callback(response);
}

void AtlasController::submitChallenge(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(application::AtlasService::submitChallenge(
                                   context,
                                   pathParameter(request, "code"),
                                   jsonBody(request)),
                               201);
        });
    callback(response);
}

void AtlasController::listSubmissions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::listSubmissions(
                context,
                optionalQuery(request, "mine") == "1",
                limitParameter(request, 100)));
        });
    callback(response);
}

void AtlasController::reviewSubmission(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(application::AtlasService::reviewSubmission(
                context, pathParameter(request, "id"), jsonBody(request)));
        });
    callback(response);
}

void AtlasController::authoring(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(
                application::AtlasService::authoring(context));
        });
    callback(response);
}

void AtlasController::saveRegion(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(
                application::AtlasService::saveRegion(context, jsonBody(request)),
                201);
        });
    callback(response);
}

void AtlasController::saveChallenge(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(
                application::AtlasService::saveChallenge(context,
                                                          jsonBody(request)),
                201);
        });
    callback(response);
}

void AtlasController::saveChapter(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(
                application::AtlasService::saveChapter(context, jsonBody(request)),
                201);
        });
    callback(response);
}

void AtlasController::publishRegion(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::publish(
                context, "REGION", pathParameter(request, "code")));
        });
    callback(response);
}

void AtlasController::publishChallenge(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::publish(
                context, "CHALLENGE", pathParameter(request, "code")));
        });
    callback(response);
}

void AtlasController::publishChapter(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::AtlasService::publish(
                context, "CHAPTER", pathParameter(request, "code")));
        });
    callback(response);
}

}  // namespace dcms::web
