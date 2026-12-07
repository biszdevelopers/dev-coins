#include "infrastructure/realtime/RealtimeHub.h"

#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace dcms::infrastructure {
namespace {
struct Entry
{
    std::string organizationId;
    drogon::WebSocketConnectionPtr connection;
};

std::mutex gMutex;
std::map<drogon::WebSocketConnection*, Entry> gConnections;
}  // namespace

void RealtimeHub::add(const std::string& organizationId,
                      const drogon::WebSocketConnectionPtr& connection)
{
    if (!connection)
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gConnections[connection.get()] = Entry{organizationId, connection};
}

void RealtimeHub::remove(const drogon::WebSocketConnectionPtr& connection)
{
    if (!connection)
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gConnections.erase(connection.get());
}

void RealtimeHub::publish(const std::string& organizationId,
                          const Json::Value& message)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    const std::string text = Json::writeString(builder, message);

    std::vector<drogon::WebSocketConnectionPtr> targets;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        for (const auto& entry : gConnections)
        {
            if (entry.second.organizationId == organizationId &&
                entry.second.connection->connected())
                targets.push_back(entry.second.connection);
        }
    }
    for (const auto& connection : targets)
        connection->send(text);
}

std::size_t RealtimeHub::connectionCount()
{
    std::lock_guard<std::mutex> lock(gMutex);
    return gConnections.size();
}

}  // namespace dcms::infrastructure
