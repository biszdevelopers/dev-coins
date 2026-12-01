#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AssetController : public drogon::HttpController<AssetController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AssetController::list, "/api/v1/assets", drogon::Get);
    ADD_METHOD_TO(AssetController::create, "/api/v1/assets", drogon::Post);
    ADD_METHOD_TO(AssetController::acquisitions,
                  "/api/v1/assets/acquisitions",
                  drogon::Post);
    ADD_METHOD_TO(AssetController::detail, "/api/v1/assets/{id}", drogon::Get);
    ADD_METHOD_TO(AssetController::valuations,
                  "/api/v1/assets/{id}/valuations",
                  drogon::Post);
    ADD_METHOD_TO(AssetController::inventory, "/api/v1/inventory", drogon::Get);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void detail(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void valuations(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void acquisitions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void inventory(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
