#include "application/notification/NotificationService.h"

#include <drogon/orm/DbClient.h>

#include <cctype>
#include <string>

#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/NotificationServiceRepository.h"

namespace dcms::application
{
namespace
{

Json::Value notificationJson(const dcms::infrastructure::Row& row)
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
    infrastructure::repositories::NotificationServiceRepository::insertNotifications(transaction, organizationId, memberId, kind, title, body, referenceType, referenceId);
}

Json::Value NotificationService::list(const std::string& organizationId,
                                      const std::string& memberId, bool unreadOnly, int limit,
                                      int offset)
{
    auto& client = infrastructure::Database::client();
    auto rows = infrastructure::repositories::NotificationServiceRepository::selectNotifications(client, organizationId, memberId, unreadOnly, limit, offset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(notificationJson(row));

    auto totals =
        infrastructure::repositories::NotificationServiceRepository::selectNotifications2(client, organizationId, memberId);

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
    auto rows = infrastructure::repositories::NotificationServiceRepository::updateNotifications(infrastructure::Database::client(), notificationId, organizationId, memberId);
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
    auto rows = infrastructure::repositories::NotificationServiceRepository::updateNotifications2(infrastructure::Database::client(), organizationId, memberId);
    Json::Value result;
    result["marked"] = static_cast<Json::Int64>(rows.size());
    return result;
}

} // namespace dcms::application
