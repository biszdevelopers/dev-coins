#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class MemberAdminRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, slug FROM organizations " "ORDER BY created_at ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO organizations (slug, name, deployment_profile) " "VALUES ($1, $2, 'LIVE') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRoles(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT code FROM roles";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT role_code FROM member_roles WHERE member_id = $1 " "ORDER BY role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, username, display_name, status, is_system " "FROM members WHERE organization_id = $1 AND lower(username) = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COUNT(*) AS total FROM members m " "JOIN member_roles r ON r.member_id = m.id " "WHERE m.organization_id = $1 AND r.role_code = 'ADMIN' " " AND m.status = 'ACTIVE' AND m.id <> $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, username, display_name, status, is_system, " " mfa_enabled, created_at::text AS created_at " "FROM members WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO organization_settings " "(organization_id, procurement_budget_usd_cents, " " opening_reference_usd_cents_per_dc, opening_reference_evidence) " "VALUES ($1, 50000, 100, " " 'Opening reference pending a verified index. " "Not a redemption promise.') ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMembers(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO members " "(organization_id, username, display_name, password_hash, status, " " is_system) VALUES ($1, '__treasury__', 'Club Treasury', '', " " 'SYSTEM', true) ON CONFLICT (organization_id, username) DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND username = '__treasury__'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_roles (member_id, role_code) " "VALUES ($1, 'MEMBER') ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWallets(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO wallets (organization_id, owner_member_id, kind) " "VALUES ($1, NULL, $2) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO members " "(organization_id, username, display_name, password_hash, status, " " is_system) VALUES ($1, $2, $3, $4, 'ACTIVE', false) " "ON CONFLICT DO NOTHING RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_roles (member_id, role_code) " "VALUES ($1, $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWallets2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO wallets (organization_id, owner_member_id, kind) " "VALUES ($1, $2, 'MEMBER')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username, display_name, status, is_system, " " mfa_enabled, created_at::text AS created_at " "FROM members WHERE organization_id = $1 " "ORDER BY is_system ASC, lower(username) ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT r.member_id::text AS member_id, r.role_code " "FROM member_roles r " "JOIN members m ON m.id = r.member_id " "WHERE m.organization_id = $1 ORDER BY r.role_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE members SET status = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM member_roles WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles3(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_roles (member_id, role_code) " "VALUES ($1, $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE members SET password_hash = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
