#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class XpController : public drogon::HttpController<XpController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(XpController::summary, "/api/v1/xp", drogon::Get);
    ADD_METHOD_TO(XpController::history, "/api/v1/xp/history", drogon::Get);
    ADD_METHOD_TO(XpController::quote, "/api/v1/xp/conversion/quote", drogon::Get);
    ADD_METHOD_TO(XpController::convert, "/api/v1/xp/conversions", drogon::Post);
    ADD_METHOD_TO(XpController::adjustRate, "/api/v1/xp/rate/adjust", drogon::Post);
    METHOD_LIST_END

    void summary(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void history(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void quote(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void convert(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void adjustRate(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

} // namespace dcms::web
