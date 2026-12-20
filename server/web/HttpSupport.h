#pragma once

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <functional>
#include <stdexcept>
#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::web {

class ApiError : public std::runtime_error
{
  public:
    ApiError(int status,
             std::string code,
             std::string message,
             Json::Value details = Json::Value::null);

    int status() const noexcept { return status_; }
    const std::string& code() const noexcept { return code_; }
    const Json::Value& details() const noexcept { return details_; }

  private:
    int status_;
    std::string code_;
    Json::Value details_;
};

drogon::HttpResponsePtr jsonResponse(Json::Value body, int status = 200);
drogon::HttpResponsePtr errorResponse(int status,
                                      const std::string& code,
                                      const std::string& message,
                                      const Json::Value& details = Json::Value::null);

using AuthHandler =
    std::function<drogon::HttpResponsePtr(const application::AuthContext&)>;

// Loads the session, enforces CSRF for state-changing requests, maps errors,
// and applies security headers.
drogon::HttpResponsePtr guarded(const drogon::HttpRequestPtr& request,
                                bool requireCsrf,
                                const AuthHandler& handler);

using PublicHandler = std::function<drogon::HttpResponsePtr()>;
drogon::HttpResponsePtr guardedPublic(const PublicHandler& handler);

Json::Value jsonBody(const drogon::HttpRequestPtr& request);
void requireJsonContentType(const drogon::HttpRequestPtr& request);

void requireRole(const application::AuthContext& context,
                 const std::string& role);
void requireAnyRole(const application::AuthContext& context,
                    std::initializer_list<const char*> roles);
void requireVerifiedMfa(const application::AuthContext& context);
void requireMcpOrRole(const application::AuthContext& context,
                      const std::string& role);

std::string pathParameter(const drogon::HttpRequestPtr& request,
                          const std::string& name);
std::string optionalQuery(const drogon::HttpRequestPtr& request,
                          const std::string& name,
                          const std::string& fallback = "");
std::int64_t requireInt64(const Json::Value& value,
                          const std::string& field,
                          std::int64_t minimum = 1);
std::int64_t optionalInt64(const Json::Value& value,
                            const std::string& field,
                            std::int64_t fallback);
std::string requireString(const Json::Value& value,
                          const std::string& field,
                          std::size_t maximumLength = 4000);
std::string optionalString(const Json::Value& value,
                           const std::string& field,
                           const std::string& fallback = "");
int limitParameter(const drogon::HttpRequestPtr& request, int fallback = 50);
int offsetParameter(const drogon::HttpRequestPtr& request);
std::string requireIdempotencyKey(const drogon::HttpRequestPtr& request);

std::string clientIp(const drogon::HttpRequestPtr& request);
std::string sqlUtc(const std::string& column);

void setSessionCookie(drogon::HttpResponsePtr& response,
                      const std::string& token,
                      int ttlHours);
void clearSessionCookie(drogon::HttpResponsePtr& response);
void applySecurityHeaders(drogon::HttpResponsePtr& response);
std::string contentDispositionHeader(const std::string& disposition,
                                     const std::string& filename);

}  // namespace dcms::web
