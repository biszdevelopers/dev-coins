#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class RealtimeHubRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id FROM sessions s " "JOIN members m ON m.id = s.member_id " "WHERE s.expires_at > now() AND m.status = 'ACTIVE' " " AND s.id::text = ANY(string_to_array($1, ','))";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
