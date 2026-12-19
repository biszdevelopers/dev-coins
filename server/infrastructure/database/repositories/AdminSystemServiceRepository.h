#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AdminSystemServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT " " (SELECT COUNT(*) FROM members WHERE organization_id = $1) AS members, " " (SELECT COUNT(*) FROM members WHERE organization_id = $1 AND status = 'ACTIVE') AS active_members, " " (SELECT COUNT(*) FROM wallets WHERE organization_id = $1) AS wallets, " " (SELECT COUNT(*) FROM ledger_transactions WHERE organization_id = $1) AS ledger_transactions, " " (SELECT COUNT(*) FROM sessions s JOIN members m ON m.id = s.member_id " " WHERE m.organization_id = $1 AND s.expires_at > now()) AS active_sessions, " " (SELECT COUNT(*) FROM audit_events WHERE organization_id = $1) AS audit_events";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSchemaMigrations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS applied FROM schema_migrations";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "PRAGMA page_count";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "PRAGMA page_size";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT pg_database_size(current_database()) AS bytes";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  std::string("SELECT a.id::text AS id, a.seq, a.event_type, " " a.reference_type, a.reference_id::text AS reference_id, " " a.payload::text AS payload, m.username AS actor_username, ") + infrastructure::sqlUtc("a.created_at") + " AS created_at " "FROM audit_events a LEFT JOIN members m ON m.id = a.actor_member_id " "WHERE a.organization_id = $1 " "ORDER BY a.seq DESC LIMIT $2 OFFSET $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT * FROM organization_settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT * FROM organization_settings WHERE organization_id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE organization_settings SET " "procurement_budget_usd_cents = $2, index_window_days = $3, " "index_min_trades = $4, index_min_categories = $5, " "index_min_members = $6, quorum_bps = $7, " "issuance_threshold_bps = $8, extraordinary_threshold_bps = $9, " "retirement_threshold_bps = $10, xp_rate_milli = $11, " "updated_at = now() WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows lockOrganization(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM organizations WHERE id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT role_code FROM member_roles WHERE member_id = $1 " "ORDER BY role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS admins FROM member_roles r " "JOIN members m ON m.id = r.member_id " "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' " "AND r.role_code = 'ADMIN'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM member_roles WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles (member_id, role_code, granted_by) " "VALUES ($1, $2, $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows pragmaIntegrity(const Db& db, Args&&... args)
    {
        static const std::string postgres = "SELECT 'ok' AS integrity_check";
        static const std::string sqlite = "PRAGMA integrity_check";
        return db.execSqlSync(db.isSqlite() ? sqlite : postgres,
                              std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows countMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT COUNT(*) AS total"
            " FROM members m WHERE m.organization_id = $1 "
            " AND ($2 = '' OR lower(m.username) LIKE '%' || lower($2) || '%' "
            "      OR lower(m.display_name) LIKE '%' || lower($2) || '%') "
            " AND ($3 = '' OR m.status = $3) "
            " AND ($4 = '' OR EXISTS (SELECT 1 FROM member_roles r "
            "      WHERE r.member_id = m.id AND r.role_code = $4)) ";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows pageMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =
            std::string("SELECT m.id::text AS id, m.username, m.display_name, "
                        "       m.status, m.mfa_enabled, ") +
            infrastructure::sqlUtc("m.created_at") +
            " AS created_at, "
            " (SELECT string_agg(r.role_code, ',' ORDER BY r.role_code) "
            "  FROM member_roles r WHERE r.member_id = m.id) AS roles"
            " FROM members m WHERE m.organization_id = $1 "
            " AND ($2 = '' OR lower(m.username) LIKE '%' || lower($2) || '%' "
            "      OR lower(m.display_name) LIKE '%' || lower($2) || '%') "
            " AND ($3 = '' OR m.status = $3) "
            " AND ($4 = '' OR EXISTS (SELECT 1 FROM member_roles r "
            "      WHERE r.member_id = m.id AND r.role_code = $4)) "
            " ORDER BY m.created_at, m.id LIMIT $5 OFFSET $6";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
