#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class XpServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, " " (SELECT round(dcpi_usd_cents_per_dc)::bigint " " FROM index_snapshots s " " WHERE s.organization_id = settings.organization_id " " AND s.stale = false " " AND s.dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1) AS index_reference " "FROM organization_settings settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpConversions(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT c.id::text AS id, c.dc_amount_minor, c.rate_milli, " " c.xp_amount, " + infrastructure::sqlUtc("c.created_at") + " AS created_at, b.earned, b.deterministic " "FROM xp_conversions c " "JOIN xp_balances b ON b.organization_id = c.organization_id " " AND b.member_id = c.member_id " "WHERE c.id = $1 AND c.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertXpEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO xp_events " "(organization_id, member_id, earned_delta, deterministic_delta, kind, " " description, reference_type, reference_id, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7, NULLIF($8, ''), " " NULLIF($9, '')::uuid) RETURNING id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT 1 FROM members WHERE id = $1 AND " "organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpBalances(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT earned, deterministic FROM xp_balances " "WHERE organization_id = $1 AND member_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberActivations(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT 1 FROM member_activations " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, m.username, " " (SELECT id::text FROM members " " WHERE organization_id = m.organization_id " " AND username = '__treasury__') AS treasury_member " "FROM members m WHERE m.id = $1 AND m.organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO monetary_proposals " "(organization_id, kind, category, status, title, rationale, " " financial_impact, supply_change, purchasing_power_impact, amount, " " recipient_wallet_id, proposer_member_id, decided_at, " " executed_transaction_id, effective_date) " "VALUES ($1, 'ISSUANCE', 'GENESIS', 'EXECUTED', $2, $3, $4, $5, $6, " " $7, $8, $9, now(), $10, current_date) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberActivations(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO member_activations " "(organization_id, member_id, ledger_transaction_id, xp_event_id, " " dc_amount_minor, xp_amount) VALUES ($1, $2, $3, $4, $5, $6)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM members WHERE organization_id = $1 " "AND lower(username) = lower($2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSelectionVouchers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(b.earned, 0) AS earned, " " COALESCE(b.deterministic, 0) AS deterministic, " " COALESCE(v.total, 0) AS verified, " " settings.xp_rate_milli, " " settings.opening_reference_usd_cents_per_dc, " " (SELECT COUNT(*) FROM selection_vouchers sv " " WHERE sv.organization_id = $1 AND sv.member_id = $2 " " AND sv.redeemed_at IS NULL) AS vouchers, " " COALESCE((SELECT fragments FROM fragment_balances f " " WHERE f.organization_id = $1 AND f.member_id = $2), 0) " " AS fragments, " " COALESCE((SELECT ordinary_pulls FROM pull_counters pc " " WHERE pc.organization_id = $1 AND pc.member_id = $2), 0) " " AS ordinary_pulls " "FROM members m " "CROSS JOIN organization_settings settings " "LEFT JOIN xp_balances b ON b.organization_id = m.organization_id " " AND b.member_id = m.id " "LEFT JOIN verified_experience v ON v.organization_id = m.organization_id " " AND v.member_id = m.id " "WHERE m.id = $2 AND m.organization_id = $1 " "AND settings.organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id, earned_delta, deterministic_delta, kind, description, " " reference_type, reference_id::text AS reference_id, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM xp_events " "WHERE organization_id = $1 AND member_id = $2 " "ORDER BY id DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpEvents2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT COUNT(*) AS total FROM xp_events " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, " " (SELECT round(dcpi_usd_cents_per_dc)::bigint " " FROM index_snapshots s " " WHERE s.organization_id = settings.organization_id " " AND s.stale = false " " AND s.dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1) AS index_reference " "FROM organization_settings settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpBalances2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(earned, 0) AS earned, " "COALESCE(deterministic, 0) AS deterministic " "FROM xp_balances WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpConversions2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT dc_amount_minor, rate_milli " "FROM xp_conversions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT balance FROM wallets WHERE id = $1 AND " "organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertXpConversions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO xp_conversions " "(organization_id, member_id, dc_amount_minor, rate_milli, " " xp_amount, ledger_transaction_id, xp_event_id) " "VALUES ($1, $2, $3, $4, $5, $6, $7) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, " " (SELECT dcpi_usd_cents_per_dc::float8 " " FROM index_snapshots s " " WHERE s.organization_id = settings.organization_id " " AND s.stale = false " " AND s.dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1) AS index_reference, " " (SELECT min(created_at) FROM xp_events e " " WHERE e.organization_id = settings.organization_id) " " AS first_event " "FROM organization_settings settings " "WHERE organization_id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpEvents3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT " "COALESCE(SUM(CASE WHEN earned_delta + deterministic_delta < 0 " " THEN -(earned_delta + deterministic_delta) ELSE 0 END), 0) " " AS consumed, " "COALESCE(SUM(CASE WHEN earned_delta + deterministic_delta > 0 " " THEN earned_delta + deterministic_delta ELSE 0 END), 0) " " AS issued " "FROM xp_events WHERE organization_id = $1 " "AND created_at > now() - interval '28 days'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpEvents4(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT (min(created_at) IS NOT NULL AND " " min(created_at) <= now() - interval '7 days') " " AS has_history " "FROM xp_events WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE organization_settings SET xp_rate_milli = $2, " "xp_rate_updated_at = now() WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertXpRateHistory(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO xp_rate_history " "(organization_id, previous_rate_milli, rate_milli, " " reference_usd_micro, consumed_xp_28, issued_xp_28, " " reliable_data, method_version, approved_by, note) " "VALUES ($1, $2, $3, $4, $5, $6, $7, '1', $8, $9) " "RETURNING id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
