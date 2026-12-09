#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class ProfileController : public drogon::HttpController<ProfileController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ProfileController::me, "/api/v1/profiles/me", drogon::Get);
    ADD_METHOD_TO(ProfileController::update, "/api/v1/profiles/me", drogon::Put);
    ADD_METHOD_TO(ProfileController::member,
                  "/api/v1/profiles/member/{username}", drogon::Get);
    ADD_METHOD_TO(ProfileController::leaderboard,
                  "/api/v1/profiles/leaderboard", drogon::Get);
    ADD_METHOD_TO(ProfileController::awardMastery,
                  "/api/v1/profiles/mastery", drogon::Post);
    METHOD_LIST_END

    void me(const drogon::HttpRequestPtr& request,
            std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void update(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void member(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void leaderboard(const drogon::HttpRequestPtr& request,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void awardMastery(const drogon::HttpRequestPtr& request,
                      std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
