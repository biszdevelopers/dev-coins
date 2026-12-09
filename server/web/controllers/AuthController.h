#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AuthController : public drogon::HttpController<AuthController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AuthController::login, "/api/v1/auth/login", drogon::Post);
    ADD_METHOD_TO(AuthController::logout, "/api/v1/auth/logout", drogon::Post);
    ADD_METHOD_TO(AuthController::me, "/api/v1/auth/me", drogon::Get);
    ADD_METHOD_TO(AuthController::changePassword,
                  "/api/v1/auth/password",
                  drogon::Post);
    ADD_METHOD_TO(AuthController::enrollMfa,
                  "/api/v1/auth/mfa/enroll",
                  drogon::Post);
    ADD_METHOD_TO(AuthController::confirmMfa,
                  "/api/v1/auth/mfa/confirm",
                  drogon::Post);
    ADD_METHOD_TO(AuthController::disableMfa,
                  "/api/v1/auth/mfa/disable",
                  drogon::Post);
    ADD_METHOD_TO(AuthController::registerMember,
                  "/api/v1/auth/register",
                  drogon::Post);
    ADD_METHOD_TO(AuthController::recoverAccount,
                  "/api/v1/auth/recover",
                  drogon::Post);
    METHOD_LIST_END

    void login(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void logout(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void me(const drogon::HttpRequestPtr& request,
            std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void changePassword(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void enrollMfa(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void confirmMfa(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void disableMfa(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void registerMember(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void recoverAccount(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
