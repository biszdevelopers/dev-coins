#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class GameContentRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows insertGameScenarios(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_scenarios " "(code, title, mode, difficulty, description, content_version, " " definition, reward_xp, published) " "VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8, true) " "ON CONFLICT (code) DO UPDATE SET " "title = EXCLUDED.title, mode = EXCLUDED.mode, " "difficulty = EXCLUDED.difficulty, " "description = EXCLUDED.description, " "content_version = EXCLUDED.content_version, " "definition = EXCLUDED.definition, reward_xp = EXCLUDED.reward_xp, " "published = true RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
