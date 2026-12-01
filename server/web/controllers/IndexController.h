#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class IndexController : public drogon::HttpController<IndexController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(IndexController::getCurrentIndex,
                  "/api/v1/index",
                  drogon::Get);
    ADD_METHOD_TO(IndexController::getHistory,
                  "/api/v1/index/history",
                  drogon::Get);
    ADD_METHOD_TO(IndexController::getBaskets,
                  "/api/v1/index/baskets",
                  drogon::Get);
    ADD_METHOD_TO(IndexController::createBasket,
                  "/api/v1/index/baskets",
                  drogon::Post);
    ADD_METHOD_TO(IndexController::createSnapshot,
                  "/api/v1/index/snapshots",
                  drogon::Post);
    METHOD_LIST_END

    void getCurrentIndex(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getHistory(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getBaskets(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createBasket(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createSnapshot(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
