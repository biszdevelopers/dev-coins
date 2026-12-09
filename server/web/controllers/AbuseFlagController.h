#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class AbuseFlagController : public drogon::HttpController<AbuseFlagController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AbuseFlagController::list, "/api/v1/abuse/flags",
                  drogon::Get);
    ADD_METHOD_TO(AbuseFlagController::scan, "/api/v1/abuse/scan",
                  drogon::Post);
    ADD_METHOD_TO(AbuseFlagController::review,
                  "/api/v1/abuse/flags/{id}/review", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void scan(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void review(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
