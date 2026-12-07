#include "web/controllers/RealtimeController.h"

#include "application/auth/AuthContext.h"
#include "infrastructure/realtime/RealtimeHub.h"

namespace dcms::web {

void RealtimeController::handleNewConnection(
    const drogon::HttpRequestPtr& request,
    const drogon::WebSocketConnectionPtr& connection)
{
    const auto context = application::findAuthContext(request);
    if (!context)
    {
        connection->shutdown(drogon::CloseCode::kViolation,
                             "A valid session is required");
        return;
    }
    infrastructure::RealtimeHub::add(context->member.organizationId,
                                     context->sessionId,
                                     connection);
    Json::Value hello;
    hello["type"] = "ready";
    hello["organization_id"] = context->member.organizationId;
    connection->sendJson(hello);
}

void RealtimeController::handleNewMessage(
    const drogon::WebSocketConnectionPtr& connection,
    std::string&& message,
    const drogon::WebSocketMessageType& type)
{
    (void)message;
    if (type == drogon::WebSocketMessageType::Ping)
        return;
    // Clients are consumers; they do not publish. Ignore payloads to avoid
    // creating an unauthenticated write channel.
}

void RealtimeController::handleConnectionClosed(
    const drogon::WebSocketConnectionPtr& connection)
{
    infrastructure::RealtimeHub::remove(connection);
}

}  // namespace dcms::web
