#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AssetLifecycleServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows query1(const Db& db, Args&&... args)
    {
        static const std::string sql =  eventSelect() + "WHERE e.organization_id = $1 AND e.asset_id = $2 " "ORDER BY e.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, condition_grade, custodian, location, " "quantity, fair_market_value_usd_cents, status, ownership_status " "FROM assets WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET condition_grade = $2, custodian = $3, " "location = $4, quantity = $5, fair_market_value_usd_cents = $6, " "status = $7 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssetEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO asset_events " "(organization_id, asset_id, kind, note, evidence, " " from_condition, to_condition, from_custodian, to_custodian, " " from_location, to_location, quantity_delta, " " value_delta_usd_cents, actor_member_id) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query5(const Db& db, Args&&... args)
    {
        static const std::string sql =  eventSelect() + "WHERE e.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query6(const Db& db, Args&&... args)
    {
        static const std::string sql =  disposalSelect() + "WHERE d.organization_id = $1 " "ORDER BY (d.status = 'PROPOSED') DESC, d.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, ownership_status, status " "FROM assets WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssetDisposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO asset_disposals " "(organization_id, asset_id, proposed_by, reason, " " expected_proceeds_usd_cents) " "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query9(const Db& db, Args&&... args)
    {
        static const std::string sql =  disposalSelect() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssetDisposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, asset_id::text AS asset_id, " "proposed_by::text AS proposed_by, status " "FROM asset_disposals WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssetDisposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE asset_disposals SET status = $2, approved_by = $3, " "decision_note = $4, decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET status = 'DISPOSED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query13(const Db& db, Args&&... args)
    {
        static const std::string sql =  disposalSelect() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string eventSelect()
    {
        return "SELECT e.id::text AS id, e.kind, e.note, e.evidence, "
               "e.from_condition, e.to_condition, e.from_custodian, e.to_custodian, "
               "e.from_location, e.to_location, e.quantity_delta, "
               "e.value_delta_usd_cents, m.username AS actor, "
               "e.created_at::text AS created_at "
               "FROM asset_events e JOIN members m ON m.id = e.actor_member_id ";
    }

    static std::string disposalSelect()
    {
        return "SELECT d.id::text AS id, d.asset_id::text AS asset_id, a.name AS asset_name, "
               "proposer.username AS proposed_by, d.reason, "
               "d.expected_proceeds_usd_cents, d.status, "
               "approver.username AS approved_by, d.decision_note, "
               "d.created_at::text AS created_at, d.decided_at::text AS decided_at "
               "FROM asset_disposals d "
               "JOIN assets a ON a.id = d.asset_id "
               "JOIN members proposer ON proposer.id = d.proposed_by "
               "LEFT JOIN members approver ON approver.id = d.approved_by ";
    }

};

}  // namespace dcms::infrastructure::repositories
