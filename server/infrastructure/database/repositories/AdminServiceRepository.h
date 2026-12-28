#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AdminServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM organizations WHERE slug = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM organizations ORDER BY created_at ASC LIMIT 2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string("SELECT m.id::text AS id, m.username, m.display_name, " " m.status, m.is_system, m.mfa_enabled, m.must_change_password, ") + infrastructure::sqlUtc("m.created_at") + " AS created_at " "FROM members m " "WHERE m.organization_id = $1 AND m.is_system = false " "ORDER BY lower(m.username)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT mr.member_id::text AS member_id, mr.role_code " "FROM member_roles mr " "JOIN members m ON m.id = mr.member_id " "WHERE m.organization_id = $1 " "ORDER BY mr.role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string( "INSERT INTO members " "(organization_id, username, display_name, password_hash, " " status, is_system) " "VALUES ($1, $2, $3, $4, 'ACTIVE', false) " "ON CONFLICT DO NOTHING RETURNING id::text, ") + infrastructure::sqlUtc("created_at") + " AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles " "(member_id, role_code, granted_by) " "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO wallets (organization_id, owner_member_id, kind) " "VALUES ($1, $2, 'MEMBER')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDisclosures(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string("SELECT d.id::text AS id, d.version, d.title, d.body, ") + infrastructure::sqlUtc("d.effective_at") + " AS effective_at, " + infrastructure::sqlUtc("d.created_at") + " AS created_at " "FROM disclosures d " "WHERE d.organization_id = $1 " "ORDER BY d.created_at DESC, d.id DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id FROM organizations WHERE id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDisclosures2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(MAX(version), 0) + 1 AS version " "FROM disclosures WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDisclosures(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string( "INSERT INTO disclosures " "(organization_id, version, title, body, effective_at, " " created_by) " "VALUES ($1, $2, $3, $4, " " CASE WHEN $5::text = '' THEN now() " " ELSE $5::text::timestamptz END, $6) " "RETURNING id::text, ") + infrastructure::sqlUtc("effective_at") + " AS effective_at, " + infrastructure::sqlUtc("created_at") + " AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string( "INSERT INTO complaints " "(organization_id, member_id, subject, body) " "VALUES ($1, $2, $3, $4) " "RETURNING id::text, ") + infrastructure::sqlUtc("created_at") + " AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query13(const Db& db, Args&&... args)
    {
        static const std::string sql =  complaintSelectSql() + "WHERE c.organization_id = $1 " "ORDER BY c.created_at DESC, c.id DESC LIMIT $2::int OFFSET $3::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM complaints WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectComplaints2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT status FROM complaints " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE complaints SET status = 'RESOLVED', resolution = $3, " "resolved_by = $4, resolved_at = now() " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query17(const Db& db, Args&&... args)
    {
        static const std::string sql =  complaintSelectSql() + "WHERE c.id = $1 AND c.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username, display_name, status, " " is_system FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET status = 'SUSPENDED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET status = 'ACTIVE' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET " "username = 'deleted-' || substr(id::text, 1, 8), " "display_name = 'Deleted member', password_hash = '', " "status = 'SUSPENDED', mfa_enabled = false, " "mfa_secret = NULL, last_totp_step = 0 " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username, display_name, status, " " is_system, mfa_enabled, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM members WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string complaintSelectSql()
    {
        return std::string(complaintSelect()) + infrastructure::sqlUtc("c.created_at") +
               " AS created_at, " + infrastructure::sqlUtc("c.resolved_at") +
               " AS resolved_at "
               "FROM complaints c "
               "JOIN members m ON m.id = c.member_id "
               "LEFT JOIN members ru ON ru.id = c.resolved_by ";
    }

    static const char* complaintSelect()
    {
        return "SELECT c.id::text AS id, c.member_id::text AS member_id, "
               "       m.username AS member_username, c.subject, c.body, c.status, "
               "       c.resolution, c.resolved_by::text AS resolved_by, "
               "       ru.username AS resolved_by_username, ";
    }

};

}  // namespace dcms::infrastructure::repositories
