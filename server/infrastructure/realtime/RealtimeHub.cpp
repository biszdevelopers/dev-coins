#include "infrastructure/realtime/RealtimeHub.h"

#include <drogon/drogon.h>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include "infrastructure/database/Database.h"

namespace dcms::infrastructure {
namespace {
struct Entry
{
    std::string organizationId;
    std::string sessionId;
    drogon::WebSocketConnectionPtr connection;
};

std::mutex gMutex;
std::map<drogon::WebSocketConnection*, Entry> gConnections;

// Shutdown must run on the event loop and must not hold gMutex, because the
// close callback re-enters remove().
void closeLater(const std::vector<drogon::WebSocketConnectionPtr>& connections)
{
    if (connections.empty())
        return;
    drogon::app().getLoop()->queueInLoop(
        [connections] {
            for (const auto& connection : connections)
            {
                if (connection && connection->connected())
                    connection->shutdown(drogon::CloseCode::kViolation,
                                         "Session ended");
            }
        });
}

// Returns true and fills `live` when the check succeeded. On a database
// error the caller keeps existing sockets rather than disconnecting everyone.
bool liveSessions(const std::vector<std::string>& sessionIds,
                  std::unordered_set<std::string>& live)
{
    if (sessionIds.empty())
        return true;
    std::string joined;
    for (const auto& id : sessionIds)
    {
        if (!joined.empty())
            joined += ',';
        joined += id;
    }
    try
    {
        auto rows = Database::client()->execSqlSync(
            "SELECT s.id::text AS id FROM sessions s "
            "JOIN members m ON m.id = s.member_id "
            "WHERE s.expires_at > now() AND m.status = 'ACTIVE' "
            "  AND s.id::text = ANY(string_to_array($1, ','))",
            joined);
        for (const auto& row : rows)
            live.insert(row["id"].as<std::string>());
        return true;
    }
    catch (const std::exception& error)
    {
        LOG_WARN << "realtime session check failed: " << error.what();
        return false;
    }
}
}  // namespace

void RealtimeHub::add(const std::string& organizationId,
                      const std::string& sessionId,
                      const drogon::WebSocketConnectionPtr& connection)
{
    if (!connection)
        return;
    std::lock_guard<std::mutex> lock(gMutex);
    gConnections[connection.get()] = Entry{organizationId, sessionId,
                                           connection};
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
    std::vector<drogon::WebSocketConnectionPtr> closing;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        std::vector<std::string> sessionIds;
        std::unordered_set<std::string> liveSet;
        for (const auto& entry : gConnections)
        {
            if (entry.second.organizationId == organizationId)
                sessionIds.push_back(entry.second.sessionId);
        }
        const bool verified = liveSessions(sessionIds, liveSet);
        if (verified)
        {
            for (auto it = gConnections.begin(); it != gConnections.end();)
            {
                if (it->second.organizationId != organizationId)
                {
                    ++it;
                    continue;
                }
                if (liveSet.find(it->second.sessionId) == liveSet.end())
                {
                    closing.push_back(it->second.connection);
                    it = gConnections.erase(it);
                    continue;
                }
                if (it->second.connection->connected())
                    targets.push_back(it->second.connection);
                ++it;
            }
        }
        else
        {
            for (const auto& entry : gConnections)
            {
                if (entry.second.organizationId == organizationId &&
                    entry.second.connection->connected())
                    targets.push_back(entry.second.connection);
            }
        }
    }
    for (const auto& connection : targets)
        connection->send(text);
    closeLater(closing);
}

void RealtimeHub::disconnectSession(const std::string& sessionId)
{
    std::vector<drogon::WebSocketConnectionPtr> closing;
    {
        std::lock_guard<std::mutex> lock(gMutex);
        for (auto it = gConnections.begin(); it != gConnections.end();)
        {
            if (it->second.sessionId == sessionId)
            {
                closing.push_back(it->second.connection);
                it = gConnections.erase(it);
                continue;
            }
            ++it;
        }
    }
    closeLater(closing);
}

std::size_t RealtimeHub::connectionCount()
{
    std::lock_guard<std::mutex> lock(gMutex);
    return gConnections.size();
}

}  // namespace dcms::infrastructure
