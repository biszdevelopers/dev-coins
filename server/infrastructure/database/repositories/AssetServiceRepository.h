#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AssetServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM members " "WHERE organization_id = $1 AND username = '__treasury__' " "AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM wallets " "WHERE organization_id = $1 AND owner_member_id = $2 AND kind = 'MEMBER'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT round(dcpi_usd_cents_per_dc)::bigint AS reference " "FROM index_snapshots " "WHERE organization_id = $1 AND stale = false " "AND dcpi_usd_cents_per_dc IS NOT NULL " "ORDER BY computed_at DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT count(*)::bigint AS total FROM assets " "WHERE organization_id = $1 " "AND ($2 = '' OR status = $2) AND ($3 = '' OR category = $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, name, description, category, " "COALESCE(owner_member_id::text, '') AS owner_member_id, " "ownership_status, condition_grade, quantity, custodian, location, " "acquisition_cost_usd_cents, fair_market_value_usd_cents, " "liquidation_value_usd_cents, status, simulated, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM assets WHERE organization_id = $1 " "AND ($2 = '' OR status = $2) AND ($3 = '' OR category = $3) " "ORDER BY created_at DESC, id DESC LIMIT $4::int OFFSET $5::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets3(const Db& db, Args&&... args)
    {
        static const std::string sql = assetSelectSql();
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetValuations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT v.id::text, v.usd_value_cents, v.method, v.condition_grade, " "v.evidence, v.valued_by::text AS valued_by, " "COALESCE(m.username, '') AS valued_by_username, " + infrastructure::sqlUtc("v.created_at") + " AS created_at FROM asset_valuations v " "LEFT JOIN members m ON m.id = v.valued_by " "WHERE v.asset_id = $1 AND v.organization_id = $2 " "ORDER BY v.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetAcquisitions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.id::text, a.seller_member_id::text AS seller_member_id, " "COALESCE(m.username, '') AS seller_username, a.usd_value_cents, " "a.haircut_bps, a.reference_price_minor, a.dc_amount, a.procurement, " "a.ledger_transaction_id::text AS ledger_transaction_id, " + infrastructure::sqlUtc("a.created_at") + " AS created_at FROM asset_acquisitions a " "LEFT JOIN members m ON m.id = a.seller_member_id " "WHERE a.asset_id = $1 AND a.organization_id = $2 " "ORDER BY a.created_at DESC LIMIT 20";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO assets " "(organization_id, name, description, category, owner_member_id, " " ownership_status, condition_grade, quantity, custodian, location, " " acquisition_cost_usd_cents, fair_market_value_usd_cents, " " liquidation_value_usd_cents, status, simulated) " "VALUES ($1, $2, $3, $4, NULL, 'CLUB', $5, $6, $7, $8, $9, $10, " " $11, 'IN_INVENTORY', $12) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertInventoryMovements(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO inventory_movements " "(organization_id, asset_id, from_owner_member_id, " " to_owner_member_id, movement_type, notes) " "VALUES ($1, $2, NULL, $3, 'ACQUISITION', $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets4(const Db& db, Args&&... args)
    {
        static const std::string sql = assetSelectSql();
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT fair_market_value_usd_cents FROM assets " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssetValuations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO asset_valuations " "(organization_id, asset_id, usd_value_cents, method, " " condition_grade, evidence, valued_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET fair_market_value_usd_cents = $1 " "WHERE id = $2 AND organization_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets6(const Db& db, Args&&... args)
    {
        static const std::string sql = assetSelectSql();
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetAcquisitions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT aa.id::text AS acquisition_id, " " aa.asset_id::text AS asset_id, " " aa.ledger_transaction_id::text AS transaction_id, " " a.name AS asset_name " "FROM asset_acquisitions aa " "JOIN assets a ON a.id = aa.asset_id " "WHERE aa.id = $1 AND aa.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, username, is_system, status FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2) " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT p.kind, p.category, p.status, p.amount, " " p.recipient_wallet_id::text AS recipient_wallet_id, " " w.owner_member_id::text AS recipient_member_id " "FROM monetary_proposals p " "LEFT JOIN wallets w ON w.id = p.recipient_wallet_id " " AND w.organization_id = p.organization_id " "WHERE p.id = $1 AND p.organization_id = $2 " "FOR UPDATE OF p";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetAcquisitions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM asset_acquisitions WHERE proposal_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT procurement_budget_usd_cents, " "opening_reference_usd_cents_per_dc " "FROM organization_settings WHERE organization_id = $1 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetAcquisitions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(sum(usd_value_cents), 0)::bigint AS spent " "FROM asset_acquisitions " "WHERE organization_id = $1 AND procurement = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO assets " "(organization_id, name, description, category, owner_member_id, " " ownership_status, condition_grade, quantity, custodian, location, " " acquisition_cost_usd_cents, fair_market_value_usd_cents, " " liquidation_value_usd_cents, status, simulated) " "VALUES ($1, $2, $3, $4, NULL, 'CLUB', $5, $6, $7, $8, $9, $9, " " $10, 'IN_INVENTORY', $11) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssetValuations2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO asset_valuations " "(organization_id, asset_id, usd_value_cents, method, " " condition_grade, evidence, valued_by) " "VALUES ($1, $2, $3, 'DMC_OPENING', $4, $5, $6) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssetAcquisitions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO asset_acquisitions " "(organization_id, asset_id, seller_member_id, usd_value_cents, " " haircut_bps, reference_price_minor, dc_amount, procurement, " " ledger_transaction_id, approved_by, proposal_id) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET status = 'EXECUTED', " "executed_transaction_id = $3, " "decided_at = COALESCE(decided_at, now()) " "WHERE id = $1 AND organization_id = $2 AND status = 'APPROVED' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertInventoryMovements2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO inventory_movements " "(organization_id, asset_id, from_owner_member_id, " " to_owner_member_id, movement_type, notes) " "VALUES ($1, $2, $3, $4, 'ACQUISITION', $5)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets7(const Db& db, Args&&... args)
    {
        static const std::string sql = assetSelectSql();
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT category, count(*)::bigint AS asset_count, " "COALESCE(sum(quantity), 0)::bigint AS total_quantity, " "COALESCE(sum(acquisition_cost_usd_cents), 0)::bigint " " AS acquisition_cost_usd_cents, " "COALESCE(sum(fair_market_value_usd_cents), 0)::bigint " " AS fair_market_value_usd_cents, " "COALESCE(sum(liquidation_value_usd_cents), 0)::bigint " " AS liquidation_value_usd_cents " "FROM assets WHERE organization_id = $1 " "AND ownership_status = 'CLUB' AND status <> 'DISPOSED' " "GROUP BY category ORDER BY category";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string assetSelectSql()
    {
        return "SELECT id::text, name, description, category, "
               "COALESCE(owner_member_id::text, '') AS owner_member_id, "
               "ownership_status, condition_grade, quantity, custodian, location, "
               "acquisition_cost_usd_cents, fair_market_value_usd_cents, "
               "liquidation_value_usd_cents, status, simulated, " +
               infrastructure::sqlUtc("created_at") +
               " AS created_at FROM assets WHERE id = $1 AND organization_id = $2";
    }

};

}  // namespace dcms::infrastructure::repositories
