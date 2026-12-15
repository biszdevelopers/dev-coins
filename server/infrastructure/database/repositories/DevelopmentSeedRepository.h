#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class DevelopmentSeedRepository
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
        static const std::string sql =  "INSERT INTO monetary_proposals " "(organization_id, kind, category, status, title, rationale, " " financial_impact, supply_change, purchasing_power_impact, amount, " " recipient_wallet_id, proposer_member_id, decided_at, " " executed_transaction_id, effective_date) " "VALUES ($1, 'ISSUANCE', $2, 'EXECUTED', $3, $4, $5, $6, $7, $8, $9, $10, " " now(), $11, current_date) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGovernanceVotes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO governance_votes " "(organization_id, proposal_id, voter_id, vote, reason) " "VALUES ($1, $2, $3, 'APPROVE', 'Development genesis allocation')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM organizations WHERE slug = 'developers-club'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO organizations (slug, name, deployment_profile) " "VALUES ('developers-club', 'Developers'' Club', 'LIVE') " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO organization_settings " "(organization_id, procurement_budget_usd_cents, " " opening_reference_usd_cents_per_dc, opening_reference_evidence) " "VALUES ($1, 50000, 100, " " 'DMC opening valuation for the pilot: 1 DC = 1.00 USD until a " " verified index exists. Not a redemption promise.')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_roles (member_id, role_code) VALUES ($1, 'MEMBER')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberActivations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_activations " "(organization_id, member_id, ledger_transaction_id, " " xp_event_id, dc_amount_minor, xp_amount) " "VALUES ($1, $2, $3, $4, 20000, 300)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMonetaryProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO monetary_proposals " "(organization_id, kind, category, status, title, rationale, " " financial_impact, supply_change, purchasing_power_impact, amount, " " proposer_member_id, decided_at, effective_date) " "VALUES ($1, 'ISSUANCE_ENVELOPE', 'EDUCATIONAL_REWARD', 'APPROVED', " " 'Term 1 educational reward envelope', " " 'Pre-authorised rewards for reviewed educational contributions', " " 'Up to 300 DC of new issuance within the term', " " 'At most 300 DC', 'Monitored monthly by the DMC', 30000, $2, now(), current_date) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGovernanceVotes2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO governance_votes " "(organization_id, proposal_id, voter_id, vote, reason) " "VALUES ($1, $2, $3, 'APPROVE', 'Pilot term reward envelope')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounties " "(organization_id, title, description, objective, deliverables, " " acceptance_criteria, category, difficulty, reward_min, reward_max, " " deadline, reviewer_id, envelope_id, status, rubric, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, 'PROGRAMMING', 'STANDARD', 500, 2000, " " now() + interval '30 days', $7, $8, 'OPEN', $9::jsonb, $7) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMarkets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO markets " "(organization_id, code, title, category, unit, reference_usd_cents) " "VALUES ($1, 'usb-c-cable-1m', 'USB-C cable, 1 m, new', " " 'Computer peripherals', 'cable', 899) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexBaskets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_baskets " "(organization_id, version, name, created_by) " "VALUES ($1, 1, 'Pilot reference basket', $2) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIndexBasketItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO index_basket_items " "(basket_id, market_id, weight_bps, reference_usd_cents) " "VALUES ($1, $2, 10000, 899)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO market_holdings (organization_id, market_id, member_id, quantity) " "VALUES ($1, $2, $3, 20)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE market_holdings SET quantity = quantity - 10 " "WHERE market_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO orders " "(organization_id, market_id, member_id, wallet_id, side, price, quantity, remaining) " "VALUES ($1, $2, $3, $4, 'SELL', 900, 10, 10) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO assets " "(organization_id, name, description, category, condition_grade, " " custodian, location, acquisition_cost_usd_cents, " " fair_market_value_usd_cents, liquidation_value_usd_cents, status) " "VALUES ($1, 'Keychron K2 mechanical keyboard', " " 'Used, UK ISO layout, minor shine on keycaps.', 'Computer hardware', " " 'USED_GOOD', 'Club Administrator', 'Club room cabinet A', 0, 2500, 1500, " " 'IN_INVENTORY') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertInventoryMovements(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO inventory_movements " "(organization_id, asset_id, to_owner_member_id, movement_type, notes) " "VALUES ($1, $2, $3, 'ACQUISITION', 'Founding donation recorded for the pilot')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO auctions " "(organization_id, asset_id, reserve_price, min_increment, ends_at, created_by) " "VALUES ($1, $2, 1500, 100, now() + interval '7 days', $3) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDisclosures(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO disclosures " "(organization_id, version, title, body, created_by) " "VALUES ($1, 1, 'What DevCoin is', $2, $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
