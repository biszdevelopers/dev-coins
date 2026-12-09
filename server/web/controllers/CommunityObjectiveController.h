#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class CommunityObjectiveController
    : public drogon::HttpController<CommunityObjectiveController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(CommunityObjectiveController::list,
                  "/api/v1/community/objectives", drogon::Get);
    ADD_METHOD_TO(CommunityObjectiveController::create,
                  "/api/v1/community/objectives", drogon::Post);
    ADD_METHOD_TO(CommunityObjectiveController::cancel,
                  "/api/v1/community/objectives/{id}/cancel", drogon::Post);
    ADD_METHOD_TO(CommunityObjectiveController::settle,
                  "/api/v1/community/objectives/{id}/settle", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancel(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void settle(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
