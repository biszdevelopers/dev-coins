#include "application/notification/NotificationService.h"

#include <drogon/orm/DbClient.h>

#include <cctype>
#include <string>

#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

Json::Value notificationJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["body"] = row["body"].as<std::string>();
    item["reference_type"] = row["reference_type"].as<std::string>();
    if (row["reference_id"].isNull())
        item["reference_id"] = Json::Value::null;
    else
        item["reference_id"] = row["reference_id"].as<std::string>();
    if (row["read_at"].isNull())
        item["read_at"] = Json::Value::null;
    else
        item["read_at"] = row["read_at"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

bool looksLikeId(const std::string& value)
{
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return true;
    if (value.size() != 36)
        return false;
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (value[index] != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }
    return true;
}

} // namespace

void NotificationService::notify(infrastructure::Transaction& transaction,
                                 const std::string& organizationId, const std::string& memberId,
                                 const std::string& kind, const std::string& title,
                                 const std::string& body, const std::string& referenceType,
                                 const std::string& referenceId)
{
    transaction.execSqlSync("INSERT INTO notifications "
                            "(organization_id, member_id, kind, title, body, reference_type, "
                            " reference_id) VALUES ($1, $2, $3, $4, $5, $6, "
                            " NULLIF($7, '')::uuid)",
                            organizationId, memberId, kind, title, body, referenceType,
                            referenceId);
}

Json::Value NotificationService::list(const std::string& organizationId,
                                      const std::string& memberId, bool unreadOnly, int limit,
                                      int offset)
{
    auto& client = infrastructure::Database::client();
    auto rows = client.execSqlSync("SELECT id::text AS id, kind, title, body, reference_type, "
                                   "       reference_id::text AS reference_id, " +
                                       web::sqlUtc("read_at") + " AS read_at, " +
                                       web::sqlUtc("created_at") +
                                       " AS created_at "
                                       "FROM notifications "
                                       "WHERE organization_id = $1 AND member_id = $2 "
                                       "AND (NOT $3::boolean OR read_at IS NULL) "
                                       "ORDER BY created_at DESC LIMIT $4::int OFFSET $5::int",
                                   organizationId, memberId, unreadOnly, limit, offset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(notificationJson(row));

    auto totals =
        client.execSqlSync("SELECT COUNT(*) AS total, "
                           "       SUM(CASE WHEN read_at IS NULL THEN 1 ELSE 0 END) AS unread "
                           "FROM notifications WHERE organization_id = $1 AND member_id = $2",
                           organizationId, memberId);

    Json::Value result;
    result["items"] = items;
    result["total"] =
        static_cast<Json::Int64>(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["unread"] =
        static_cast<Json::Int64>(totals.empty() ? 0 : totals[0]["unread"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value NotificationService::markRead(const std::string& organizationId,
                                          const std::string& memberId,
                                          const std::string& notificationId)
{
    if (!looksLikeId(notificationId))
        throw web::ApiError(404, "NOTIFICATION_NOT_FOUND", "Notification not found");
    auto rows = infrastructure::Database::client().execSqlSync(
        "UPDATE notifications SET read_at = COALESCE(read_at, now()) "
        "WHERE id = $1 AND organization_id = $2 AND member_id = $3 "
        "RETURNING id::text AS id",
        notificationId, organizationId, memberId);
    if (rows.empty())
        throw web::ApiError(404, "NOTIFICATION_NOT_FOUND", "Notification not found");
    Json::Value result;
    result["id"] = notificationId;
    result["read"] = true;
    return result;
}

Json::Value NotificationService::markAllRead(const std::string& organizationId,
                                             const std::string& memberId)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "UPDATE notifications SET read_at = now() "
        "WHERE organization_id = $1 AND member_id = $2 AND read_at IS NULL "
        "RETURNING id",
        organizationId, memberId);
    Json::Value result;
    result["marked"] = static_cast<Json::Int64>(rows.size());
    return result;
}

} // namespace dcms::application
