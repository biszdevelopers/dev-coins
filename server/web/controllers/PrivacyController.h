#pragma once

#include <drogon/HttpController.h>

namespace dcms::web {

class PrivacyController : public drogon::HttpController<PrivacyController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PrivacyController::exportData,
                  "/api/v1/privacy/export",
                  drogon::Get);
    ADD_METHOD_TO(PrivacyController::requestDeletion,
                  "/api/v1/privacy/deletion-request",
                  drogon::Post);
    METHOD_LIST_END

    void exportData(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void requestDeletion(const drogon::HttpRequestPtr& request,
                         std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
