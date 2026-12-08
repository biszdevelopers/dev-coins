#include "web/controllers/XpController.h"

#include <charconv>
#include <string>

#include "application/xp/XpService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{
namespace
{

std::int64_t queryAmount(const drogon::HttpRequestPtr& request, const std::string& name)
{
    const std::string raw = request->getParameter(name);
    if (raw.empty())
        return 0;
    std::int64_t value = 0;
    const auto parsed = std::from_chars(raw.data(), raw.data() + raw.size(), value);
    if (parsed.ec != std::errc() || parsed.ptr != raw.data() + raw.size() || value < 0)
        throw ApiError(400, "INVALID_FIELD",
                       name + " must be a non-negative "
                              "integer");
    return value;
}

} // namespace

void XpController::summary(const drogon::HttpRequestPtr& request,
                           std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::XpService::summary(
                             context, optionalQuery(request, "member_username")));
                     }));
}

void XpController::history(const drogon::HttpRequestPtr& request,
                           std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::XpService::history(
                             context, limitParameter(request), offsetParameter(request)));
                     }));
}

void XpController::quote(const drogon::HttpRequestPtr& request,
                         std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::XpService::conversionQuote(
                             context, queryAmount(request, "dc_amount")));
                     }));
}

void XpController::convert(const drogon::HttpRequestPtr& request,
                           std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::XpService::convert(
                             context, requireIdempotencyKey(request),
                             requireInt64(body, "dc_amount", 100),
                             static_cast<int>(requireInt64(body, "rate_milli", 4000))));
                     }));
}

void XpController::adjustRate(const drogon::HttpRequestPtr& request,
                              std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         requireJsonContentType(request);
                         const Json::Value body = jsonBody(request);
                         return jsonResponse(application::XpService::adjustRate(
                             context, optionalString(body, "note")));
                     }));
}

} // namespace dcms::web
