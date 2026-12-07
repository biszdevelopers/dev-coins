#pragma once

#include <drogon/WebSocketConnection.h>

#include <json/json.h>

#include <string>

namespace dcms::infrastructure {

// Process-wide registry of authenticated WebSocket connections, grouped by
// organisation. Publishing is safe from any thread.
class RealtimeHub
{
  public:
    static void add(const std::string& organizationId,
                    const drogon::WebSocketConnectionPtr& connection);
    static void remove(const drogon::WebSocketConnectionPtr& connection);
    static void publish(const std::string& organizationId,
                        const Json::Value& message);
    static std::size_t connectionCount();
};

}  // namespace dcms::infrastructure
