#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AuthContextRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS session_id, s.csrf_token, s.mfa_verified, " " m.id::text AS member_id, m.organization_id::text, " " m.username, m.display_name, m.mfa_enabled, m.must_change_password, " " o.name AS organization_name, o.slug AS organization_slug, " " o.deployment_profile " "FROM sessions s " "JOIN members m ON m.id = s.member_id " "JOIN organizations o ON o.id = m.organization_id " "WHERE s.token_hash = $1 AND s.expires_at > now() " " AND m.status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT role_code FROM member_roles WHERE member_id = $1 " "ORDER BY role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
