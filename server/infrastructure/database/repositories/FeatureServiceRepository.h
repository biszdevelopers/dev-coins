#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class FeatureServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectFeatureFlags(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT code, enabled FROM feature_flags";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectFeatureFlags2(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string("SELECT f.code, f.enabled, f.reason, ") + infrastructure::sqlUtc("f.updated_at") + " AS updated_at, m.username AS updated_by " "FROM feature_flags f LEFT JOIN members m ON m.id = f.updated_by";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertFeatureFlags(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO feature_flags (code, enabled, updated_by, " "updated_at, reason) VALUES ($1, $2, $3, now(), $4) " "ON CONFLICT (code) DO UPDATE SET " "enabled = EXCLUDED.enabled, updated_by = EXCLUDED.updated_by, " "updated_at = EXCLUDED.updated_at, reason = EXCLUDED.reason";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
