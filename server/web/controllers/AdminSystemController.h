#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AdminSystemController
    : public drogon::HttpController<AdminSystemController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AdminSystemController::publicFeatures,
                  "/api/v1/features",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::listFeatures,
                  "/api/v1/admin/features",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::updateFeature,
                  "/api/v1/admin/features/{code}",
                  drogon::Put);
    ADD_METHOD_TO(AdminSystemController::overview,
                  "/api/v1/admin/overview",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::audit,
                  "/api/v1/admin/audit",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::settings,
                  "/api/v1/admin/settings",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::updateSettings,
                  "/api/v1/admin/settings",
                  drogon::Put);
    ADD_METHOD_TO(AdminSystemController::members,
                  "/api/v1/admin/members",
                  drogon::Get);
    ADD_METHOD_TO(AdminSystemController::setMemberRoles,
                  "/api/v1/admin/members/{id}/roles",
                  drogon::Put);
    METHOD_LIST_END

    void publicFeatures(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listFeatures(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void updateFeature(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void overview(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void audit(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void settings(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void updateSettings(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void members(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void setMemberRoles(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
