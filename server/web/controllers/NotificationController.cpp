#include "web/controllers/NotificationController.h"

#include "application/notification/NotificationService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void NotificationController::list(const drogon::HttpRequestPtr& request,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false,
                     [&](const application::AuthContext& context)
                     {
                         const bool unreadOnly = optionalQuery(request, "unread") == "1";
                         return jsonResponse(application::NotificationService::list(
                             context.member.organizationId, context.member.id, unreadOnly,
                             limitParameter(request, 50), offsetParameter(request)));
                     }));
}

void NotificationController::markRead(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::NotificationService::markRead(
                             context.member.organizationId, context.member.id,
                             pathParameter(request, "id")));
                     }));
}

void NotificationController::markAllRead(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true,
                     [&](const application::AuthContext& context)
                     {
                         return jsonResponse(application::NotificationService::markAllRead(
                             context.member.organizationId, context.member.id));
                     }));
}

} // namespace dcms::web
