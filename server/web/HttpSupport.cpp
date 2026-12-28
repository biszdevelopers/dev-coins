#include "web/HttpSupport.h"

#include <drogon/drogon.h>
#include <drogon/orm/Exception.h>

#include <charconv>
#include <sstream>

#include "infrastructure/configuration/Config.h"
#include "infrastructure/database/Dialect.h"
#include "infrastructure/security/Security.h"

namespace dcms::web {
namespace {

constexpr std::size_t kMaximumBodyBytes = 1024 * 1024;

Json::Value errorBody(const std::string& code,
                      const std::string& message,
                      const Json::Value& details)
{
    Json::Value error;
    error["error"]["code"] = code;
    error["error"]["message"] = message;
    if (!details.isNull())
        error["error"]["details"] = details;
    return error;
}

std::int64_t parseInteger(const std::string& text,
                          const std::string& field,
                          std::int64_t minimum)
{
    std::int64_t value = 0;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc() || result.ptr != end)
        throw ApiError(400, "INVALID_FIELD",
                       field + " must be an integer");
    if (value < minimum)
        throw ApiError(400, "INVALID_FIELD",
                       field + " must be at least " + std::to_string(minimum));
    return value;
}

}  // namespace

ApiError::ApiError(int status,
                   std::string code,
                   std::string message,
                   Json::Value details)
    : std::runtime_error(message),
      status_(status),
      code_(std::move(code)),
      details_(std::move(details))
{
}

drogon::HttpResponsePtr jsonResponse(Json::Value body, int status)
{
    auto response = drogon::HttpResponse::newHttpJsonResponse(body);
    response->setStatusCode(static_cast<drogon::HttpStatusCode>(status));
    response->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    return response;
}

drogon::HttpResponsePtr errorResponse(int status,
                                      const std::string& code,
                                      const std::string& message,
                                      const Json::Value& details)
{
    return jsonResponse(errorBody(code, message, details), status);
}

void applySecurityHeaders(drogon::HttpResponsePtr& response)
{
    if (!response)
        return;
    response->addHeader("X-Content-Type-Options", "nosniff");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("Referrer-Policy", "same-origin");
    response->addHeader("Cross-Origin-Opener-Policy", "same-origin");
    response->addHeader("Cross-Origin-Resource-Policy", "same-origin");
    response->addHeader(
        "Permissions-Policy",
        "camera=(), microphone=(), geolocation=(), payment=(), usb=()");
    response->addHeader("Cache-Control", "no-store, no-transform");
    response->addHeader("Pragma", "no-cache");
    if (infrastructure::runtimeConfig().cookieSecure)
        response->addHeader("Strict-Transport-Security",
                            "max-age=31536000; includeSubDomains");
}

drogon::HttpResponsePtr guarded(const drogon::HttpRequestPtr& request,
                                bool requireCsrf,
                                const AuthHandler& handler)
{
    try
    {
        auto context = application::findAuthContext(request);
        if (!context)
            throw ApiError(401, "UNAUTHENTICATED",
                           "A valid session is required");
        if (requireCsrf)
        {
            const std::string supplied =
                request->getHeader("x-csrf-token");
            if (supplied.empty() ||
                !infrastructure::constantTimeEquals(supplied,
                                                    context->csrfToken))
                throw ApiError(403, "CSRF_FAILED",
                               "Missing or invalid CSRF token");
        }
        if (context->member.mustChangePassword)
        {
            const std::string path = request->path();
            if (path != "/api/v1/auth/me" &&
                path != "/api/v1/auth/password" &&
                path != "/api/v1/auth/logout")
                throw ApiError(
                    403,
                    "PASSWORD_CHANGE_REQUIRED",
                    "You must choose a new password before continuing.");
        }
        auto response = handler(*context);
        applySecurityHeaders(response);
        return response;
    }
    catch (const ApiError& error)
    {
        if (error.status() == 401 || error.status() == 403)
            LOG_WARN << "request denied status=" << error.status()
                     << " code=" << error.code();
        auto response =
            errorResponse(error.status(), error.code(), error.what(),
                          error.details());
        applySecurityHeaders(response);
        return response;
    }
    catch (const drogon::orm::DrogonDbException& error)
    {
        LOG_ERROR << "database error: " << error.base().what();
        auto response = errorResponse(500, "DATABASE_ERROR",
                                      "The operation could not be completed");
        applySecurityHeaders(response);
        return response;
    }
    catch (const std::exception& error)
    {
        LOG_ERROR << "request error: " << error.what();
        auto response = errorResponse(500, "INTERNAL_ERROR",
                                      "The operation could not be completed");
        applySecurityHeaders(response);
        return response;
    }
}

drogon::HttpResponsePtr guardedPublic(const PublicHandler& handler)
{
    try
    {
        auto response = handler();
        applySecurityHeaders(response);
        return response;
    }
    catch (const ApiError& error)
    {
        if (error.status() == 401 || error.status() == 403)
            LOG_WARN << "request denied status=" << error.status()
                     << " code=" << error.code();
        auto response =
            errorResponse(error.status(), error.code(), error.what(),
                          error.details());
        applySecurityHeaders(response);
        return response;
    }
    catch (const drogon::orm::DrogonDbException& error)
    {
        LOG_ERROR << "database error: " << error.base().what();
        auto response = errorResponse(500, "DATABASE_ERROR",
                                      "The operation could not be completed");
        applySecurityHeaders(response);
        return response;
    }
    catch (const std::exception& error)
    {
        LOG_ERROR << "public request error: " << error.what();
        auto response = errorResponse(500, "INTERNAL_ERROR",
                                      "The operation could not be completed");
        applySecurityHeaders(response);
        return response;
    }
}

Json::Value jsonBody(const drogon::HttpRequestPtr& request)
{
    if (request->body().size() > kMaximumBodyBytes)
        throw ApiError(413, "PAYLOAD_TOO_LARGE", "Request body is too large");
    if (request->body().empty())
        throw ApiError(400, "INVALID_JSON", "A JSON body is required");

    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(std::string(request->body()));
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        throw ApiError(400, "INVALID_JSON", "Malformed JSON: " + errors);
    if (!value.isObject())
        throw ApiError(400, "INVALID_JSON", "The JSON body must be an object");
    return value;
}

void requireJsonContentType(const drogon::HttpRequestPtr& request)
{
    const std::string contentType = request->getHeader("content-type");
    if (contentType.find("application/json") != 0)
        throw ApiError(415, "UNSUPPORTED_MEDIA_TYPE",
                       "Content-Type must be application/json");
}

void requireRole(const application::AuthContext& context,
                 const std::string& role)
{
    if (!context.member.hasRole(role))
        throw ApiError(403, "FORBIDDEN",
                       "This action requires the " + role + " role");
}

void requireAnyRole(const application::AuthContext& context,
                    std::initializer_list<const char*> roles)
{
    for (const char* role : roles)
    {
        if (context.member.hasRole(role))
            return;
    }
    throw ApiError(403, "FORBIDDEN",
                   "You do not have permission for this action");
}

void requireVerifiedMfa(const application::AuthContext& context)
{
    if (!context.member.mfaEnabled || !context.sessionMfaVerified)
        throw ApiError(403,
                       "MFA_REQUIRED_FOR_DMC",
                       "A session that passed multi-factor authentication is "
                       "required for this action");
}

void requireMcpOrRole(const application::AuthContext& context,
                      const std::string& role)
{
    requireAnyRole(context, {role.c_str(), "ADMIN"});
}

std::string pathParameter(const drogon::HttpRequestPtr& request,
                          const std::string& name)
{
    // Drogon stores regex route captures in routing parameters; query string
    // parameters are separate. A route has at most one capture in this API.
    const auto& routing = request->getRoutingParameters();
    if (!routing.empty())
        return routing[0];
    std::string value = request->getParameter(name);
    if (value.empty())
        throw ApiError(400, "MISSING_PARAMETER",
                       "Missing path parameter: " + name);
    return value;
}

std::string optionalQuery(const drogon::HttpRequestPtr& request,
                          const std::string& name,
                          const std::string& fallback)
{
    const std::string value = request->getParameter(name);
    return value.empty() ? fallback : value;
}

std::int64_t requireInt64(const Json::Value& value,
                          const std::string& field,
                          std::int64_t minimum)
{
    if (!value.isMember(field))
        throw ApiError(400, "MISSING_FIELD", field + " is required");
    const auto& member = value[field];
    if (member.isString())
        return parseInteger(member.asString(), field, minimum);
    if (member.type() != Json::intValue && member.type() != Json::uintValue)
        throw ApiError(400, "INVALID_FIELD", field + " must be an integer");
    const auto parsed = member.asInt64();
    if (parsed < minimum)
        throw ApiError(400, "INVALID_FIELD",
                       field + " must be at least " + std::to_string(minimum));
    return parsed;
}

std::int64_t optionalInt64(const Json::Value& value,
                            const std::string& field,
                            std::int64_t fallback)
{
    if (!value.isMember(field) || value[field].isNull())
        return fallback;
    return requireInt64(value, field, 0);
}

std::string requireString(const Json::Value& value,
                          const std::string& field,
                          std::size_t maximumLength)
{
    if (!value.isMember(field) || !value[field].isString())
        throw ApiError(400, "MISSING_FIELD", field + " is required");
    const std::string text = value[field].asString();
    if (text.empty())
        throw ApiError(400, "INVALID_FIELD", field + " may not be empty");
    if (text.size() > maximumLength)
        throw ApiError(400, "INVALID_FIELD", field + " is too long");
    return text;
}

std::string optionalString(const Json::Value& value,
                           const std::string& field,
                           const std::string& fallback)
{
    if (!value.isMember(field) || value[field].isNull())
        return fallback;
    if (!value[field].isString())
        throw ApiError(400, "INVALID_FIELD", field + " must be a string");
    const std::string text = value[field].asString();
    if (text.size() > 8000)
        throw ApiError(400, "INVALID_FIELD", field + " is too long");
    return text;
}

int limitParameter(const drogon::HttpRequestPtr& request, int fallback)
{
    const std::string raw = request->getParameter("limit");
    if (raw.empty())
        return fallback;
    const auto value = parseInteger(raw, "limit", 1);
    return value > 200 ? 200 : static_cast<int>(value);
}

int offsetParameter(const drogon::HttpRequestPtr& request)
{
    const std::string raw = request->getParameter("offset");
    if (raw.empty())
        return 0;
    const auto value = parseInteger(raw, "offset", 0);
    return value > 1000000 ? 1000000 : static_cast<int>(value);
}

std::string requireIdempotencyKey(const drogon::HttpRequestPtr& request)
{
    const std::string key = request->getHeader("idempotency-key");
    if (key.size() < 8 || key.size() > 128)
        throw ApiError(400, "IDEMPOTENCY_KEY_REQUIRED",
                       "Idempotency-Key header (8-128 characters) is required");
    return key;
}

std::string clientIp(const drogon::HttpRequestPtr& request)
{
    if (infrastructure::runtimeConfig().trustProxy)
    {
        // The trusted proxy appends the peer it saw, so the right-most entry
        // is the one value a client cannot forge. Taking the left-most would
        // let the caller rotate the header and bypass the auth rate limit.
        const std::string forwarded = request->getHeader("x-forwarded-for");
        const auto comma = forwarded.rfind(',');
        std::string last = comma == std::string::npos
            ? forwarded
            : forwarded.substr(comma + 1);
        const auto begin = last.find_first_not_of(" \t");
        const auto end = last.find_last_not_of(" \t");
        if (begin != std::string::npos && end - begin + 1 <= 64)
            return last.substr(begin, end - begin + 1);
    }
    return request->peerAddr().toIp();
}

std::string sqlUtc(const std::string& column)
{
    return infrastructure::sqlUtc(column);
}

void setSessionCookie(drogon::HttpResponsePtr& response,
                      const std::string& token,
                      int ttlHours)
{
    std::string cookie = infrastructure::runtimeConfig().sessionCookieName() +
                         "=" + token +
                         "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" +
                         std::to_string(ttlHours * 3600);
    if (infrastructure::runtimeConfig().cookieSecure)
        cookie += "; Secure";
    response->addHeader("Set-Cookie", cookie);
}

void clearSessionCookie(drogon::HttpResponsePtr& response)
{
    std::string cookie =
        infrastructure::runtimeConfig().sessionCookieName() +
        "=deleted; Path=/; HttpOnly; SameSite=Strict; Max-Age=0";
    if (infrastructure::runtimeConfig().cookieSecure)
        cookie += "; Secure";
    response->addHeader("Set-Cookie", cookie);
}

std::string contentDispositionHeader(const std::string& disposition,
                                     const std::string& filename)
{
    std::string fallback;
    std::string encoded;
    static const char hex[] = "0123456789ABCDEF";
    for (const unsigned char character : filename)
    {
        const bool safeFallback =
            character >= 0x20 && character < 0x7f && character != '"' &&
            character != '\\' && character != '/' && character != ';';
        fallback += safeFallback ? static_cast<char>(character) : '_';
        const bool attribute =
            (character >= 'A' && character <= 'Z') ||
            (character >= 'a' && character <= 'z') ||
            (character >= '0' && character <= '9') ||
            character == '!' || character == '#' || character == '$' ||
            character == '&' || character == '+' || character == '-' ||
            character == '.' || character == '^' || character == '_' ||
            character == '`' || character == '|' || character == '~';
        if (attribute)
            encoded += static_cast<char>(character);
        else
        {
            encoded += '%';
            encoded += hex[character >> 4];
            encoded += hex[character & 0x0f];
        }
    }
    if (fallback.empty())
        fallback = "download";
    return disposition + "; filename=\"" + fallback +
           "\"; filename*=UTF-8''" + encoded;
}

}  // namespace dcms::web
