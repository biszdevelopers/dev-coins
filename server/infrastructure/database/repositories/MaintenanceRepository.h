#pragma once

#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class MaintenanceRepository
{
  public:
    template <typename... Args>
    static drogon::orm::Result probe(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static drogon::orm::Result deleteExpiredSessions(const Db& db,
                                                     Args&&... args)
    {
        static const std::string sql =
            "DELETE FROM sessions WHERE expires_at < now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static drogon::orm::Result deleteStaleIdempotencyKeys(
        const Db& db, Args&&... args)
    {
        static const std::string sql =
            "DELETE FROM idempotency_keys "
            "WHERE created_at < now() - interval '30 days'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static drogon::orm::Result firstActiveAdministrator(const Db& db,
                                                        Args&&... args)
    {
        static const std::string sql =
            "SELECT m.id::text AS member_id, m.organization_id::text "
            "AS organization_id FROM members m "
            "WHERE m.status = 'ACTIVE' AND EXISTS ("
            "  SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
            "  AND r.role_code = 'ADMIN') "
            "ORDER BY m.created_at LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }
};

}  // namespace dcms::infrastructure::repositories
