#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class NotificationController : public drogon::HttpController<NotificationController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(NotificationController::list, "/api/v1/notifications", drogon::Get);
    ADD_METHOD_TO(NotificationController::markRead, "/api/v1/notifications/{id}/read",
                  drogon::Post);
    ADD_METHOD_TO(NotificationController::markAllRead, "/api/v1/notifications/read-all",
                  drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void markRead(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void markAllRead(const drogon::HttpRequestPtr& request,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

} // namespace dcms::web
