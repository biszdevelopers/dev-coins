#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class AssetLifecycleController
    : public drogon::HttpController<AssetLifecycleController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AssetLifecycleController::events,
                  "/api/v1/assets/{id}/events", drogon::Get);
    ADD_METHOD_TO(AssetLifecycleController::recordEvent,
                  "/api/v1/assets/{id}/events", drogon::Post);
    ADD_METHOD_TO(AssetLifecycleController::disposals,
                  "/api/v1/assets/disposals", drogon::Get);
    ADD_METHOD_TO(AssetLifecycleController::proposeDisposal,
                  "/api/v1/assets/{id}/disposals", drogon::Post);
    ADD_METHOD_TO(AssetLifecycleController::decideDisposal,
                  "/api/v1/assets/disposals/{id}/decide", drogon::Post);
    METHOD_LIST_END

    void events(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void recordEvent(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void disposals(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void proposeDisposal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decideDisposal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
