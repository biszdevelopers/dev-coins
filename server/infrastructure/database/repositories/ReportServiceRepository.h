#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ReportServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT kind, COALESCE(SUM(balance), 0)::bigint AS total " "FROM wallets WHERE organization_id = $1 GROUP BY kind";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerTransactions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT lt.kind, " " COALESCE(SUM(CASE WHEN le.amount > 0 THEN le.amount ELSE 0 END), 0)::bigint AS positive_total, " " COALESCE(SUM(CASE WHEN le.amount < 0 THEN -le.amount ELSE 0 END), 0)::bigint AS negative_total " "FROM ledger_transactions lt " "JOIN ledger_entries le ON le.transaction_id = lt.id " "WHERE lt.organization_id = $1 " "AND lt.kind IN ('ISSUANCE', 'RETIREMENT') " "AND lt.created_at >= now() - interval '30 days' " "GROUP BY lt.kind";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTrades(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS trade_count, " " COALESCE(SUM(price::numeric * quantity), 0)::bigint AS volume, " " COALESCE(SUM(quantity), 0)::bigint AS quantity " "FROM trades WHERE organization_id = $1 " "AND created_at >= now() - interval '30 days'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(w.balance, 0)::bigint AS balance " "FROM members m " "LEFT JOIN wallets w ON w.owner_member_id = m.id " "AND w.kind = 'MEMBER' AND w.organization_id = m.organization_id " "WHERE m.organization_id = $1 AND m.is_system = false " "ORDER BY balance ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT price, SUM(remaining)::bigint AS quantity FROM orders " "WHERE organization_id = $1 AND side = 'BUY' " "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 " "GROUP BY price ORDER BY price DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT price, SUM(remaining)::bigint AS quantity FROM orders " "WHERE organization_id = $1 AND side = 'SELL' " "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 " "GROUP BY price ORDER BY price ASC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS asset_count, " " COALESCE(SUM(fair_market_value_usd_cents), 0)::bigint AS fmv, " " COALESCE(SUM(liquidation_value_usd_cents), 0)::bigint AS liquidation " "FROM assets WHERE organization_id = $1 " "AND ownership_status = 'CLUB' AND status = 'IN_INVENTORY'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, b.version AS basket_version, " + infrastructure::sqlUtc("s.computed_at") + " AS computed_at, s.observation_count, s.category_count, " " s.member_count, s.stale, " " s.dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, " " s.fisher_index_bps, s.vwap_minor::text AS vwap_minor, " " s.twap_minor::text AS twap_minor " "FROM index_snapshots s " "JOIN index_baskets b ON b.id = s.basket_id " "WHERE s.organization_id = $1 " "ORDER BY s.computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT opening_reference_usd_cents_per_dc::text AS reference " "FROM organization_settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT e.seq, e.event_type, e.reference_type, " " e.reference_id::text AS reference_id, " " e.payload::text AS payload, e.prev_hash, e.hash, " " e.occurred_at_text, COALESCE(m.username, '') AS actor_username, " + infrastructure::sqlUtc("e.created_at") + " AS created_at " "FROM audit_events e " "LEFT JOIN members m ON m.id = e.actor_member_id " "WHERE e.organization_id = $1 " "ORDER BY e.seq DESC LIMIT $2::int OFFSET $3::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, b.version AS basket_version, " + infrastructure::sqlUtc("s.computed_at") + " AS computed_at, s.observation_count, s.category_count, " " s.member_count, s.stale, " " s.dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, " " s.fisher_index_bps " "FROM index_snapshots s " "JOIN index_baskets b ON b.id = s.basket_id " "WHERE s.organization_id = $1 " "ORDER BY s.computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
