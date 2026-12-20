#include "web/controllers/AuthController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>
#include <trantor/utils/Logger.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>

#include "application/auth/AuthService.h"
#include "application/member/MemberLifecycleService.h"
#include "infrastructure/configuration/Config.h"
#include "infrastructure/realtime/RealtimeHub.h"
#include "web/HttpSupport.h"
#include "web/RateLimiter.h"

namespace dcms::web {
namespace {

RateLimiter& loginLimiter()
{
    static RateLimiter limiter(5, std::chrono::minutes(5));
    return limiter;
}

RateLimiter& accountLoginLimiter()
{
    static RateLimiter limiter(10, std::chrono::minutes(5));
    return limiter;
}

RateLimiter& mfaLimiter()
{
    static RateLimiter limiter(5, std::chrono::minutes(5));
    return limiter;
}

RateLimiter& lifecycleLimiter()
{
    static RateLimiter limiter(10, std::chrono::minutes(15));
    return limiter;
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

Json::Value statusBody(const char* status)
{
    Json::Value body;
    body["status"] = status;
    return body;
}

}  // namespace

void AuthController::login(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guardedPublic([&]() -> drogon::HttpResponsePtr {
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        const std::string username = requireString(body, "username", 100);
        const std::string password = requireString(body, "password", 200);
        const std::string code = optionalString(body, "code", "");
        const std::string organizationSlug =
            optionalString(body, "organization_slug", "");

        RateLimiter& limiter = loginLimiter();
        RateLimiter& accountLimiter = accountLoginLimiter();
        const std::string ip = clientIp(request);
        const std::string usernameKey = lowerCopy(username);
        const std::string key = ip + "|" + usernameKey;
        const std::string accountKey = "login-account|" + usernameKey;
        if (limiter.blocked(key) || accountLimiter.blocked(accountKey))
            throw ApiError(429,
                           "TOO_MANY_ATTEMPTS",
                           "Too many failed login attempts; try again later");

        std::string userAgent = request->getHeader("user-agent");
        if (userAgent.size() > 500)
            userAgent.resize(500);

        try
        {
            auto existing = application::findAuthContext(request);
            const auto session = application::AuthService::login(
                username,
                password,
                code,
                organizationSlug,
                ip,
                userAgent,
                existing ? existing->sessionId : "");
            limiter.clear(key);
            accountLimiter.clear(accountKey);

            Json::Value payload;
            const Json::Value profile =
                application::AuthService::memberProfile(session.member);
            payload["member"] = profile;
            payload["roles"] = profile["roles"];
            payload["organization"] = profile["organization"];
            payload["csrf_token"] = session.csrfToken;
            auto result = jsonResponse(payload);
            const int ttlHours = std::max(
                1, infrastructure::runtimeConfig().sessionTtlHours);
            setSessionCookie(result, session.token, ttlHours);
            return result;
        }
        catch (const ApiError& error)
        {
            if (error.code() == "INVALID_CREDENTIALS" ||
                error.code() == "MFA_REQUIRED")
            {
                limiter.recordFailure(key);
                accountLimiter.recordFailure(accountKey);
                LOG_WARN << "login failed username=" << username
                         << " ip=" << ip << " code=" << error.code();
            }
            throw;
        }
    });
    callback(response);
}

void AuthController::logout(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            application::AuthService::logout(context);
            infrastructure::RealtimeHub::disconnectSession(
                context.sessionId);
            auto result = jsonResponse(statusBody("ok"));
            clearSessionCookie(result);
            return result;
        });
    callback(response);
}

void AuthController::me(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            Json::Value payload;
            const Json::Value profile =
                application::AuthService::memberProfile(context.member);
            payload["member"] = profile;
            payload["roles"] = profile["roles"];
            payload["organization"] = profile["organization"];
            payload["csrf_token"] = context.csrfToken;
            return jsonResponse(payload);
        });
    callback(response);
}

void AuthController::changePassword(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string currentPassword =
                requireString(body, "current_password", 200);
            const std::string newPassword =
                requireString(body, "new_password", 200);
            const std::string code = optionalString(body, "code");
            RateLimiter& limiter = mfaLimiter();
            const std::string key =
                "password-change|" + clientIp(request) + "|" +
                context.member.username;
            if (limiter.blocked(key))
                throw ApiError(429,
                               "TOO_MANY_ATTEMPTS",
                               "Too many password change attempts; try again later");
            try
            {
                application::AuthService::changePassword(
                    context, currentPassword, newPassword, code);
                limiter.clear(key);
            }
            catch (const ApiError& error)
            {
                if (error.code() == "INVALID_CREDENTIALS" ||
                    error.code() == "INVALID_CODE")
                    limiter.recordFailure(key);
                throw;
            }
            return jsonResponse(statusBody("ok"));
        });
    callback(response);
}

void AuthController::enrollMfa(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string currentPassword =
                requireString(body, "current_password", 200);
            RateLimiter& limiter = mfaLimiter();
            const std::string key =
                "mfa-enroll|" + clientIp(request) + "|" +
                context.member.username;
            if (limiter.blocked(key))
                throw ApiError(429,
                               "TOO_MANY_ATTEMPTS",
                               "Too many MFA enrollment attempts; try again later");
            application::MfaEnrollment enrollment;
            try
            {
                enrollment = application::AuthService::beginMfaEnrollment(
                    context, currentPassword);
                limiter.clear(key);
            }
            catch (const ApiError& error)
            {
                if (error.code() == "INVALID_CREDENTIALS")
                    limiter.recordFailure(key);
                throw;
            }
            Json::Value payload;
            payload["secret"] = enrollment.secret;
            payload["otpauth_uri"] = enrollment.otpauthUri;
            return jsonResponse(payload);
        });
    callback(response);
}

void AuthController::confirmMfa(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string code = requireString(body, "code", 20);
            RateLimiter& limiter = mfaLimiter();
            const std::string key =
                "mfa|" + clientIp(request) + "|" + context.member.username;
            if (limiter.blocked(key))
                throw ApiError(429,
                               "TOO_MANY_ATTEMPTS",
                               "Too many MFA attempts; try again later");
            try
            {
                application::AuthService::confirmMfaEnrollment(context, code);
                limiter.clear(key);
            }
            catch (const ApiError& error)
            {
                if (error.code() == "INVALID_CODE" ||
                    error.code() == "INVALID_CREDENTIALS")
                    limiter.recordFailure(key);
                throw;
            }
            Json::Value payload;
            payload["mfa_enabled"] = true;
            return jsonResponse(payload);
        });
    callback(response);
}

void AuthController::disableMfa(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string currentPassword =
                requireString(body, "current_password", 200);
            const std::string code = requireString(body, "code", 20);
            RateLimiter& limiter = mfaLimiter();
            const std::string key =
                "mfa|" + clientIp(request) + "|" + context.member.username;
            if (limiter.blocked(key))
                throw ApiError(429,
                               "TOO_MANY_ATTEMPTS",
                               "Too many MFA attempts; try again later");
            try
            {
                application::AuthService::disableMfa(context,
                                                     currentPassword,
                                                     code);
                limiter.clear(key);
            }
            catch (const ApiError& error)
            {
                if (error.code() == "INVALID_CODE" ||
                    error.code() == "INVALID_CREDENTIALS")
                    limiter.recordFailure(key);
                throw;
            }
            Json::Value payload;
            payload["mfa_enabled"] = false;
            return jsonResponse(payload);
        });
    callback(response);
}

void AuthController::registerMember(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guardedPublic([&]() -> drogon::HttpResponsePtr {
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        RateLimiter& limiter = lifecycleLimiter();
        const std::string key = "register|" + clientIp(request);
        if (limiter.blocked(key))
            throw ApiError(429,
                           "TOO_MANY_ATTEMPTS",
                           "Too many invitation attempts; try again later");
        try
        {
            auto result =
                jsonResponse(application::MemberLifecycleService::registerMember(
                                 body),
                             201);
            limiter.clear(key);
            return result;
        }
        catch (const ApiError& error)
        {
            if (error.code() == "INVALID_INVITATION")
                limiter.recordFailure(key);
            throw;
        }
    });
    callback(response);
}

void AuthController::recoverAccount(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guardedPublic([&]() -> drogon::HttpResponsePtr {
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        RateLimiter& limiter = lifecycleLimiter();
        const std::string key = "recover|" + clientIp(request);
        if (limiter.blocked(key))
            throw ApiError(429,
                           "TOO_MANY_ATTEMPTS",
                           "Too many recovery attempts; try again later");
        try
        {
            auto result =
                jsonResponse(application::MemberLifecycleService::recoverAccount(
                    body));
            limiter.clear(key);
            return result;
        }
        catch (const ApiError& error)
        {
            if (error.code() == "INVALID_RECOVERY")
                limiter.recordFailure(key);
            throw;
        }
    });
    callback(response);
}

}  // namespace dcms::web
