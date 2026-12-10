#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class DeadlineSuspensionController
    : public drogon::HttpController<DeadlineSuspensionController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(DeadlineSuspensionController::list,
                  "/api/v1/deadlines/suspensions", drogon::Get);
    ADD_METHOD_TO(DeadlineSuspensionController::create,
                  "/api/v1/deadlines/suspensions", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
