#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AuthServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT role_code FROM member_roles WHERE member_id = $1 " "ORDER BY role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, m.organization_id::text AS organization_id, " " m.username, m.display_name, m.password_hash, m.mfa_enabled, " " m.must_change_password, m.mfa_secret, o.name AS organization_name, " " o.slug AS organization_slug, o.deployment_profile " "FROM members m " "JOIN organizations o ON o.id = m.organization_id " "WHERE lower(m.username) = lower($1) " " AND m.status = 'ACTIVE' AND m.is_system = false " " AND ($2 = '' OR lower(o.slug) = lower($2)) " "ORDER BY o.created_at ASC, m.created_at ASC, m.id ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT last_totp_step FROM members WHERE id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET last_totp_step = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM sessions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO sessions " "(member_id, token_hash, csrf_token, expires_at, ip_address, " " user_agent, mfa_verified, mfa_verified_at) " "VALUES ($1, $2, $3, now() + ($4::int * interval '1 hour'), " " $5, $6, $7, CASE WHEN $7 THEN now() ELSE NULL END)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT password_hash, mfa_enabled, mfa_secret, last_totp_step " "FROM members " "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET password_hash = $3, last_totp_step = $4, " " must_change_password = false " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1 AND id <> $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT password_hash, mfa_enabled FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET mfa_secret = $3, mfa_enabled = false " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT mfa_enabled, mfa_secret, last_totp_step FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET mfa_enabled = true, last_totp_step = $3 " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE sessions SET mfa_verified = true, mfa_verified_at = now() " "WHERE id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1 AND id <> $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT password_hash, mfa_enabled, mfa_secret, last_totp_step " "FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET mfa_enabled = false, mfa_secret = NULL, " "last_totp_step = $3 WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE sessions SET mfa_verified = false, mfa_verified_at = NULL " "WHERE id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1 AND id <> $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
