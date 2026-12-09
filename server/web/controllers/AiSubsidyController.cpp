#include "web/controllers/AiSubsidyController.h"

#include "application/ai/AiSubsidyService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AiSubsidyController::models(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::models(context));
                     }));
}

void AiSubsidyController::eligibility(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::eligibility(context));
                     }));
}

void AiSubsidyController::createModel(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AiSubsidyService::createModel(
                                 context, jsonBody(request)),
                             201);
                     }));
}

void AiSubsidyController::claims(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::claims(
                                 context,
                                 optionalQuery(request, "status"),
                                 limitParameter(request),
                                 offsetParameter(request)));
                     }));
}

void AiSubsidyController::claim(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::claim(
                                 context, pathParameter(request, "id")));
                     }));
}

void AiSubsidyController::createClaim(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AiSubsidyService::createClaim(
                                 context,
                                 requireIdempotencyKey(request),
                                 jsonBody(request)),
                             201);
                     }));
}

void AiSubsidyController::reviewClaim(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AiSubsidyService::reviewClaim(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

void AiSubsidyController::cancelClaim(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::cancelClaim(
                                 context, pathParameter(request, "id")));
                     }));
}

void AiSubsidyController::appeals(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [&](const application::AuthContext& context) {
                         return jsonResponse(
                             application::AiSubsidyService::appeals(
                                 context,
                                 optionalQuery(request, "mine") == "1",
                                 limitParameter(request, 100)));
                     }));
}

void AiSubsidyController::createAppeal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AiSubsidyService::createAppeal(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)),
                             201);
                     }));
}

void AiSubsidyController::decideAppeal(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [&](const application::AuthContext& context) {
                         requireJsonContentType(request);
                         return jsonResponse(
                             application::AiSubsidyService::decideAppeal(
                                 context,
                                 pathParameter(request, "id"),
                                 jsonBody(request)));
                     }));
}

}  // namespace dcms::web
