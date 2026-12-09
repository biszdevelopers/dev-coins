#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class SanctionController : public drogon::HttpController<SanctionController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(SanctionController::list, "/api/v1/sanctions", drogon::Get);
    ADD_METHOD_TO(SanctionController::propose, "/api/v1/sanctions",
                  drogon::Post);
    ADD_METHOD_TO(SanctionController::approve,
                  "/api/v1/sanctions/{id}/approve", drogon::Post);
    ADD_METHOD_TO(SanctionController::reject,
                  "/api/v1/sanctions/{id}/reject", drogon::Post);
    ADD_METHOD_TO(SanctionController::appeal,
                  "/api/v1/sanctions/{id}/appeal", drogon::Post);
    ADD_METHOD_TO(SanctionController::decideAppeal,
                  "/api/v1/sanctions/{id}/appeal-decide", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void propose(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void approve(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void reject(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void appeal(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decideAppeal(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
