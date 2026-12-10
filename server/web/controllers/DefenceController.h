#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class DefenceController : public drogon::HttpController<DefenceController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(DefenceController::list, "/api/v1/defences", drogon::Get);
    ADD_METHOD_TO(DefenceController::schedule,
                  "/api/v1/bounties/submissions/{id}/defence", drogon::Post);
    ADD_METHOD_TO(DefenceController::ask, "/api/v1/defences/{id}/questions",
                  drogon::Post);
    ADD_METHOD_TO(DefenceController::respond,
                  "/api/v1/defences/{id}/responses", drogon::Post);
    ADD_METHOD_TO(DefenceController::complete,
                  "/api/v1/defences/{id}/complete", drogon::Post);
    ADD_METHOD_TO(DefenceController::decline,
                  "/api/v1/defences/{id}/decline", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void schedule(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void ask(const drogon::HttpRequestPtr& request,
             std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void respond(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void complete(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void decline(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
