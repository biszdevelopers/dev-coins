#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class VerificationController
    : public drogon::HttpController<VerificationController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(VerificationController::get,
                  "/api/v1/bounties/submissions/{id}/verification",
                  drogon::Get);
    ADD_METHOD_TO(VerificationController::save,
                  "/api/v1/bounties/submissions/{id}/verification",
                  drogon::Put);
    METHOD_LIST_END

    void get(const drogon::HttpRequestPtr& request,
             std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void save(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
