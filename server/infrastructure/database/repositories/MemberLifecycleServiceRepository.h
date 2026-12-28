#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class MemberLifecycleServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberInvitations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.id::text AS id, i.roles::text AS roles, i.created_at, " " i.expires_at, i.used_at, i.used_member_id::text AS used_member_id, " " i.revoked_at, (i.expires_at <= now()) AS is_expired, " " creator.username AS created_by_username " "FROM member_invitations i " "JOIN members creator ON creator.id = i.created_by " "WHERE i.organization_id = $1 " "ORDER BY i.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberInvitations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_invitations " "(organization_id, token_hash, roles, expires_at, created_by) " "VALUES ($1, $2, $3::jsonb, now() + make_interval(hours => $4), $5) " "RETURNING id::text AS id, created_at, expires_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberInvitations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.id::text AS id, i.roles::text AS roles, i.created_at, " " i.expires_at, i.used_at, i.used_member_id::text AS used_member_id, " " i.revoked_at, false AS is_expired, " " creator.username AS created_by_username " "FROM member_invitations i " "JOIN members creator ON creator.id = i.created_by " "WHERE i.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberInvitations3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, used_at, revoked_at " "FROM member_invitations " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberInvitations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_invitations SET revoked_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username, is_system " "FROM members WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAccountRecoveryTokens(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO account_recovery_tokens " "(organization_id, member_id, token_hash, reset_mfa, expires_at, created_by) " "VALUES ($1, $2, $3, $4, now() + make_interval(mins => $5), $6) " "RETURNING id::text AS id, expires_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberInvitations4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT i.id::text AS id, i.organization_id::text AS organization_id, " " i.roles::text AS roles, i.created_by::text AS created_by, " " i.created_at, i.expires_at, i.used_at, i.revoked_at, " " (i.expires_at <= now()) AS is_expired, " " o.slug AS organization_slug " "FROM member_invitations i " "JOIN organizations o ON o.id = i.organization_id " "WHERE i.token_hash = $1 FOR UPDATE OF i";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO members " "(organization_id, username, display_name, password_hash, status, is_system) " "VALUES ($1, $2, $3, $4, 'ACTIVE', false) " "ON CONFLICT DO NOTHING RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles (member_id, role_code, granted_by) " "VALUES ($1, $2, $3) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles (member_id, role_code, granted_by) " "VALUES ($1, 'MEMBER', $2) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO wallets (organization_id, owner_member_id, kind) " "VALUES ($1, $2, 'MEMBER')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberInvitations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_invitations " "SET used_at = now(), used_member_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAccountRecoveryTokens(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, " " member_id::text AS member_id, created_by::text AS created_by, " " reset_mfa, used_at, expires_at, (expires_at <= now()) AS is_expired " "FROM account_recovery_tokens WHERE token_hash = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username FROM members " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET password_hash = $2, " " must_change_password = false, " " mfa_enabled = CASE WHEN $3 THEN false ELSE mfa_enabled END, " " mfa_secret = CASE WHEN $3 THEN NULL ELSE mfa_secret END, " " last_totp_step = CASE WHEN $3 THEN 0 ELSE last_totp_step END " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembersPasswordReset(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET password_hash = $2, " " must_change_password = true, " " mfa_enabled = CASE WHEN $3 THEN false ELSE mfa_enabled END, " " mfa_secret = CASE WHEN $3 THEN NULL ELSE mfa_secret END, " " last_totp_step = CASE WHEN $3 THEN 0 ELSE last_totp_step END " "WHERE id = $1 AND organization_id = $4";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions(const Db& db, Args&&... args)
    {
        static const std::string sql = "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAccountRecoveryTokens(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE account_recovery_tokens SET used_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
