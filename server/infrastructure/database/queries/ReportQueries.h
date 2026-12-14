#pragma once

#include <cstdint>
#include <string>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::queries {

inline std::int64_t scalarInt64(const Db& db,
                                const std::string& sql,
                                const std::string& organizationId)
{
    auto rows = db.execSqlSync(sql, organizationId);
    if (rows.empty())
        return 0;
    return rows[0][0].as<std::int64_t>();
}

inline std::int64_t unbalancedLedgerTransactions(
    const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM ("
        "  SELECT lt.id FROM ledger_transactions lt "
        "  LEFT JOIN ledger_entries le ON le.transaction_id = lt.id "
        "  WHERE lt.organization_id = $1 GROUP BY lt.id "
        "  HAVING COALESCE(SUM(le.amount), 0) <> 0 OR COUNT(le.id) < 2"
        ") bad",
        organizationId);
}

inline std::int64_t walletLedgerMismatches(const Db& db,
                                           const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM wallets w "
        "LEFT JOIN ("
        "  SELECT le.wallet_id, SUM(le.amount) AS ledger_balance "
        "  FROM ledger_entries le "
        "  JOIN wallets owned ON owned.id = le.wallet_id "
        "  WHERE owned.organization_id = $1 GROUP BY le.wallet_id"
        ") l ON l.wallet_id = w.id "
        "WHERE w.organization_id = $1 "
        "AND w.balance <> COALESCE(l.ledger_balance, 0)",
        organizationId);
}

inline std::int64_t countWallets(const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM wallets WHERE organization_id = $1",
        organizationId);
}

inline std::int64_t countMemberWallets(const Db& db,
                                       const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM wallets WHERE organization_id = $1 "
        "AND kind = 'MEMBER'",
        organizationId);
}

inline std::int64_t countMembers(const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM members WHERE organization_id = $1 "
        "AND is_system = false",
        organizationId);
}

inline std::int64_t countLedgerTransactions(const Db& db,
                                            const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM ledger_transactions WHERE organization_id = $1",
        organizationId);
}

inline std::int64_t countAssetAcquisitions30d(
    const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM asset_acquisitions "
        "WHERE organization_id = $1 AND created_at >= now() - interval '30 days'",
        organizationId);
}

inline std::int64_t countCompletedAuctions30d(
    const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM auctions WHERE organization_id = $1 "
        "AND status = 'COMPLETED' AND ends_at >= now() - interval '30 days'",
        organizationId);
}

inline std::int64_t countDistinctTraders30d(
    const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(DISTINCT member_id) AS traders FROM ("
        "  SELECT buyer_id AS member_id FROM trades "
        "  WHERE organization_id = $1 "
        "  AND created_at >= now() - interval '30 days' "
        "  UNION "
        "  SELECT seller_id FROM trades "
        "  WHERE organization_id = $1 "
        "  AND created_at >= now() - interval '30 days'"
        ") t",
        organizationId);
}

inline std::int64_t countActiveMembers(const Db& db,
                                       const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM members WHERE organization_id = $1 "
        "AND status = 'ACTIVE' AND is_system = false",
        organizationId);
}

inline std::int64_t countAuditEvents(const Db& db,
                                     const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM audit_events WHERE organization_id = $1",
        organizationId);
}

inline std::int64_t countClubAssets(const Db& db,
                                    const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM assets WHERE organization_id = $1 "
        "AND ownership_status = 'CLUB' AND status = 'IN_INVENTORY'",
        organizationId);
}

inline std::int64_t countTrades(const Db& db, const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM trades WHERE organization_id = $1",
        organizationId);
}

inline std::int64_t countDisclosures(const Db& db,
                                     const std::string& organizationId)
{
    return scalarInt64(
        db,
        "SELECT COUNT(*) FROM disclosures WHERE organization_id = $1",
        organizationId);
}

}  // namespace dcms::infrastructure::queries
