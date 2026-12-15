#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ClassroomSeedRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows insertMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO members " "(organization_id, username, display_name, password_hash, status, is_system) " "VALUES ($1, $2, $3, $4, $5, $6) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles (member_id, role_code, granted_by) " "VALUES ($1, $2, NULLIF($3, '')::uuid) ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO wallets (organization_id, owner_member_id, kind) " "VALUES ($1, NULLIF($2, '')::uuid, $3) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO monetary_proposals " "(organization_id, kind, category, status, title, rationale, " " financial_impact, supply_change, purchasing_power_impact, amount, " " recipient_wallet_id, proposer_member_id, decided_at, " " executed_transaction_id, effective_date) " "VALUES ($1, 'ISSUANCE', 'GENESIS', 'EXECUTED', $2, " " 'Simulated classroom genesis allocation', " " 'Simulation only', 'Simulated supply increase', " " 'Simulation only', $3, $4, $5, now(), $6, current_date) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGovernanceVotes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO governance_votes " "(organization_id, proposal_id, voter_id, vote, reason) " "VALUES ($1, $2, $3, 'APPROVE', 'Simulated classroom setup')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM organizations WHERE slug = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO organizations (slug, name, deployment_profile) " "VALUES ($1, $2, 'GAME_SIMULATION') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO organization_settings " "(organization_id, procurement_budget_usd_cents, " " opening_reference_usd_cents_per_dc, opening_reference_evidence, " " index_min_trades, index_min_categories, index_min_members) " "VALUES ($1, 0, 100, " " 'Simulation-only classroom opening reference', 2, 1, 2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMarkets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO markets " "(organization_id, code, title, category, unit, reference_usd_cents) " "VALUES ($1, 'sim-notebook', 'Simulated notebook', 'Stationery', " " 'notebook', 500) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO market_holdings " "(organization_id, market_id, member_id, quantity) " "VALUES ($1, $2, $3, 0)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO orders " "(organization_id, market_id, member_id, wallet_id, side, price, quantity, remaining) " "VALUES ($1, $2, $3, $4, 'SELL', 500, 5, 5)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDisclosures(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO disclosures " "(organization_id, version, title, body, created_by) " "VALUES ($1, 1, 'Simulation notice', $2, $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
