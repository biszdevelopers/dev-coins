#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class DeadlineSuspensionServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows query1(const Db& db, Args&&... args)
    {
        static const std::string sql =  suspensionSelect() + "WHERE s.organization_id = $1 ORDER BY s.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT ($2::timestamptz > $1::timestamptz) AS ordered, " "($2::timestamptz > now()) AS future";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM members WHERE id = $1 AND organization_id = $2 " "AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectReferences(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM bounties WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM bounty_milestones WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDeadlineSuspensions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO deadline_suspensions " "(organization_id, scope, member_id, reference_type, reference_id, " " original_deadline, revised_deadline, reason, authorized_by) " "VALUES ($1, $2, NULLIF($3, '')::uuid, $4, " " NULLIF($5, '')::uuid, $6::timestamptz, " " $7::timestamptz, $8, $9) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query5(const Db& db, Args&&... args)
    {
        static const std::string sql =  suspensionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string suspensionSelect()
    {
        return "SELECT s.id::text AS id, s.scope, s.member_id::text AS member_id, "
               "m.username AS member, s.reference_type, s.reference_id::text AS reference_id, "
               "s.original_deadline::text AS original_deadline, "
               "s.revised_deadline::text AS revised_deadline, s.reason, "
               "authorizer.username AS authorized_by, "
               "s.announced_at::text AS announced_at, s.created_at::text AS created_at "
               "FROM deadline_suspensions s "
               "JOIN members authorizer ON authorizer.id = s.authorized_by "
               "LEFT JOIN members m ON m.id = s.member_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
