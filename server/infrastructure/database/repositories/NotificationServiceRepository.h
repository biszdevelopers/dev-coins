#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class NotificationServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows insertNotifications(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO notifications " "(organization_id, member_id, kind, title, body, reference_type, " " reference_id) VALUES ($1, $2, $3, $4, $5, $6, " " NULLIF($7, '')::uuid)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectNotifications(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, kind, title, body, reference_type, " " reference_id::text AS reference_id, " + infrastructure::sqlUtc("read_at") + " AS read_at, " + infrastructure::sqlUtc("created_at") + " AS created_at " "FROM notifications " "WHERE organization_id = $1 AND member_id = $2 " "AND (NOT $3::boolean OR read_at IS NULL) " "ORDER BY created_at DESC LIMIT $4::int OFFSET $5::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectNotifications2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COUNT(*) AS total, " " SUM(CASE WHEN read_at IS NULL THEN 1 ELSE 0 END) AS unread " "FROM notifications WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateNotifications(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE notifications SET read_at = COALESCE(read_at, now()) " "WHERE id = $1 AND organization_id = $2 AND member_id = $3 " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateNotifications2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE notifications SET read_at = now() " "WHERE organization_id = $1 AND member_id = $2 AND read_at IS NULL " "RETURNING id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
