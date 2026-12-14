#pragma once
#include "infrastructure/database/Db.h"

#include <json/json.h>

#include <string>

namespace drogon::orm
{
class Transaction;
}

namespace dcms::application
{

class NotificationService
{
  public:
    // Inserts an in-application notification inside the caller's transaction.
    static void notify(infrastructure::Transaction& transaction, const std::string& organizationId,
                       const std::string& memberId, const std::string& kind,
                       const std::string& title, const std::string& body,
                       const std::string& referenceType = "", const std::string& referenceId = "");

    static Json::Value list(const std::string& organizationId, const std::string& memberId,
                            bool unreadOnly, int limit, int offset);

    static Json::Value markRead(const std::string& organizationId, const std::string& memberId,
                                const std::string& notificationId);

    static Json::Value markAllRead(const std::string& organizationId, const std::string& memberId);
};

} // namespace dcms::application
