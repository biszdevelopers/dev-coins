#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class OutboxRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectOutboxEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id, organization_id::text AS organization_id, topic " "FROM outbox_events WHERE processed_at IS NULL " "ORDER BY id ASC LIMIT 100 FOR UPDATE SKIP LOCKED";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateOutboxEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE outbox_events SET processed_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
