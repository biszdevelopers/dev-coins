#include "web/controllers/AdminSystemController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <string>

#include "application/admin/AdminSystemService.h"
#include "application/admin/FeatureService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AdminSystemController::publicFeatures(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guardedPublic([&]() -> drogon::HttpResponsePtr {
        Json::Value body;
        body["features"] = application::FeatureService::publicMap();
        body["maintenance_mode"] = application::FeatureService::maintenanceMode();
        return jsonResponse(body);
    });
    callback(response);
}

void AdminSystemController::listFeatures(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            requireAnyRole(context, {"ADMIN", "AUDITOR"});
            return jsonResponse(application::FeatureService::list());
        });
    callback(response);
}

void AdminSystemController::updateFeature(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            if (!body.isMember("enabled") || !body["enabled"].isBool())
                throw ApiError(400, "INVALID_FIELD",
                               "enabled must be a boolean");
            const std::string reason =
                body.isMember("reason") && body["reason"].isString()
                    ? body["reason"].asString()
                    : "";
            return jsonResponse(application::FeatureService::update(
                context,
                pathParameter(request, "code"),
                body["enabled"].asBool(),
                reason));
        });
    callback(response);
}

void AdminSystemController::overview(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminSystemService::overview(context));
        });
    callback(response);
}

void AdminSystemController::audit(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminSystemService::auditEvents(
                context, limitParameter(request), offsetParameter(request)));
        });
    callback(response);
}

void AdminSystemController::settings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(
                application::AdminSystemService::settings(context));
        });
    callback(response);
}

void AdminSystemController::updateSettings(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(
                application::AdminSystemService::updateSettings(context, body));
        });
    callback(response);
}

void AdminSystemController::members(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AdminSystemService::members(
                context,
                optionalQuery(request, "query"),
                optionalQuery(request, "status"),
                optionalQuery(request, "role"),
                limitParameter(request),
                offsetParameter(request)));
        });
    callback(response);
}

void AdminSystemController::setMemberRoles(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            return jsonResponse(
                application::AdminSystemService::setMemberRoles(
                    context, pathParameter(request, "id"), body));
        });
    callback(response);
}

}  // namespace dcms::web
