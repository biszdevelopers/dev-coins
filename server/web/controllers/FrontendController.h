#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class FrontendController : public drogon::HttpController<FrontendController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(FrontendController::appBundle, "/assets/app.js", drogon::Get);
    METHOD_LIST_END

    void appBundle(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
