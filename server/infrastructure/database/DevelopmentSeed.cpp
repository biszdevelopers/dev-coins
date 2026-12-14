#include "infrastructure/database/DevelopmentSeed.h"

#include <drogon/orm/DbClient.h>

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "application/xp/XpService.h"
#include "domain/common/Serialization.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"

namespace dcms::infrastructure {
namespace {

std::string one(const drogon::orm::Result& result,
                const std::string& column,
                const std::string& context)
{
    if (result.empty())
        throw std::runtime_error("seed: missing result for " + context);
    return result[0][column].as<std::string>();
}

std::string insertMember(infrastructure::Transaction& tx,
                         const std::string& organizationId,
                         const std::string& username,
                         const std::string& displayName,
                         const std::string& password,
                         const std::string& status,
                         bool isSystem)
{
    const std::string hash = password.empty() ? "" : hashPassword(password);
    auto result = tx.execSqlSync(
        "INSERT INTO members "
        "(organization_id, username, display_name, password_hash, status, is_system) "
        "VALUES ($1, $2, $3, $4, $5, $6) RETURNING id::text",
        organizationId,
        username,
        displayName,
        hash,
        status,
        isSystem);
    return one(result, "id", "member " + username);
}

void grantRole(infrastructure::Transaction& tx,
               const std::string& memberId,
               const std::string& role,
               const std::string& grantedBy)
{
    tx.execSqlSync(
        "INSERT INTO member_roles (member_id, role_code, granted_by) "
        "VALUES ($1, $2, NULLIF($3, '')::uuid) ON CONFLICT DO NOTHING",
        memberId,
        role,
        grantedBy);
}

std::string createWallet(infrastructure::Transaction& tx,
                         const std::string& organizationId,
                         const std::string& kind,
                         const std::string& ownerMemberId)
{
    auto result = tx.execSqlSync(
        "INSERT INTO wallets (organization_id, owner_member_id, kind) "
        "VALUES ($1, NULLIF($2, '')::uuid, $3) RETURNING id::text",
        organizationId,
        ownerMemberId,
        kind);
    return one(result, "id", "wallet " + kind);
}

std::string memberWallet(infrastructure::Transaction& tx,
                         const std::string& organizationId,
                         const std::string& memberId)
{
    return application::memberWalletId(tx, organizationId, memberId);
}

std::string executeIssuance(infrastructure::Transaction& tx,
                            const std::string& organizationId,
                            const std::string& adminId,
                            const std::vector<std::string>& voterIds,
                            const std::string& recipientWallet,
                            std::int64_t amount,
                            const std::string& category,
                            const std::string& title,
                            const std::string& rationale)
{
    const std::string issuanceWallet =
        application::systemWalletId(tx, organizationId, "ISSUANCE_CONTROL");
    const std::string transactionId = application::postLedgerTransaction(
        tx,
        {organizationId,
         "ISSUANCE",
         title,
         "SEED_GENESIS",
         "",
         adminId,
         {{issuanceWallet, -amount}, {recipientWallet, amount}}});

    auto proposal = tx.execSqlSync(
        "INSERT INTO monetary_proposals "
        "(organization_id, kind, category, status, title, rationale, "
        " financial_impact, supply_change, purchasing_power_impact, amount, "
        " recipient_wallet_id, proposer_member_id, decided_at, "
        " executed_transaction_id, effective_date) "
        "VALUES ($1, 'ISSUANCE', $2, 'EXECUTED', $3, $4, $5, $6, $7, $8, $9, $10, "
        "        now(), $11, current_date) RETURNING id::text",
        organizationId,
        category,
        title,
        rationale,
        "Initial development seed allocation",
        "Increases outstanding DC by " + std::to_string(amount) + " minor units",
        "Not measured for seed data",
        amount,
        recipientWallet,
        adminId,
        transactionId);
    const std::string proposalId = one(proposal, "id", "seed proposal");
    for (const auto& voterId : voterIds)
    {
        tx.execSqlSync(
            "INSERT INTO governance_votes "
            "(organization_id, proposal_id, voter_id, vote, reason) "
            "VALUES ($1, $2, $3, 'APPROVE', 'Development genesis allocation')",
            organizationId,
            proposalId,
            voterId);
    }

    Json::Value payload;
    payload["proposal_id"] = proposalId;
    payload["transaction_id"] = transactionId;
    payload["amount"] = static_cast<Json::Int64>(amount);
    payload["category"] = category;
    appendAuditEvent(tx,
                     organizationId,
                     adminId,
                     "GENESIS_ISSUANCE_EXECUTED",
                     "monetary_proposal",
                     proposalId,
                     payload);

    return transactionId;
}

}  // namespace

Json::Value seedDevelopment(const Config& config)
{
    if (config.isProduction())
        throw std::runtime_error("refusing to seed a production environment");
    Database::initialize(config);

    return inTransaction([](infrastructure::Transaction& tx) {
        Json::Value summary;
        auto existing = tx.execSqlSync(
            "SELECT id::text FROM organizations WHERE slug = 'developers-club'");
        if (!existing.empty())
        {
            summary["seeded"] = false;
            summary["message"] = "Developers' Club organisation already exists";
            return summary;
        }

        auto organization = tx.execSqlSync(
            "INSERT INTO organizations (slug, name, deployment_profile) "
            "VALUES ('developers-club', 'Developers'' Club', 'LIVE') "
            "RETURNING id::text");
        const std::string organizationId =
            one(organization, "id", "organization");
        tx.execSqlSync(
            "INSERT INTO organization_settings "
            "(organization_id, procurement_budget_usd_cents, "
            " opening_reference_usd_cents_per_dc, opening_reference_evidence) "
            "VALUES ($1, 50000, 100, "
            " 'DMC opening valuation for the pilot: 1 DC = 1.00 USD until a "
            " verified index exists. Not a redemption promise.')",
            organizationId);

        const std::string treasuryMember = insertMember(
            tx,
            organizationId,
            "__treasury__",
            "Club Treasury",
            "",
            "SYSTEM",
            true);
        const std::string treasuryWallet =
            createWallet(tx, organizationId, "TREASURY", "");
        createWallet(tx, organizationId, "ESCROW", "");
        createWallet(tx, organizationId, "ISSUANCE_CONTROL", "");
        createWallet(tx, organizationId, "RETIREMENT_CONTROL", "");
        tx.execSqlSync(
            "INSERT INTO member_roles (member_id, role_code) VALUES ($1, 'MEMBER')",
            treasuryMember);

        const std::string admin = insertMember(tx,
                                               organizationId,
                                               "admin",
                                               "Club Administrator",
                                               "ChangeMe!Admin1",
                                               "ACTIVE",
                                               false);
        grantRole(tx, admin, "ADMIN", admin);
        grantRole(tx, admin, "DMC_MEMBER", admin);
        grantRole(tx, admin, "MARKET_ADMIN", admin);
        grantRole(tx, admin, "BOUNTY_REVIEWER", admin);
        createWallet(tx, organizationId, "MEMBER", admin);

        const std::string evaluator1 = insertMember(tx,
                                                    organizationId,
                                                    "evaluator1",
                                                    "Evaluator One",
                                                    "ChangeMe!Eval1",
                                                    "ACTIVE",
                                                    false);
        grantRole(tx, evaluator1, "DMC_MEMBER", admin);
        grantRole(tx, evaluator1, "EVALUATOR", admin);
        grantRole(tx, evaluator1, "BOUNTY_REVIEWER", admin);
        grantRole(tx, evaluator1, "AUDITOR", admin);
        createWallet(tx, organizationId, "MEMBER", evaluator1);

        const std::string evaluator2 = insertMember(tx,
                                                    organizationId,
                                                    "evaluator2",
                                                    "Evaluator Two",
                                                    "ChangeMe!Eval2",
                                                    "ACTIVE",
                                                    false);
        grantRole(tx, evaluator2, "DMC_MEMBER", admin);
        grantRole(tx, evaluator2, "EVALUATOR", admin);
        grantRole(tx, evaluator2, "AUDITOR", admin);
        createWallet(tx, organizationId, "MEMBER", evaluator2);

        const std::string alice = insertMember(tx,
                                               organizationId,
                                               "alice",
                                               "Alice Chen",
                                               "ChangeMe!Alice1",
                                               "ACTIVE",
                                               false);
        grantRole(tx, alice, "MEMBER", admin);
        const std::string aliceWallet =
            createWallet(tx, organizationId, "MEMBER", alice);

        const std::string bob = insertMember(tx,
                                             organizationId,
                                             "bob",
                                             "Bob Ramos",
                                             "ChangeMe!Bob1",
                                             "ACTIVE",
                                             false);
        grantRole(tx, bob, "MEMBER", admin);
        const std::string bobWallet =
            createWallet(tx, organizationId, "MEMBER", bob);

        const std::vector<std::string> voters = {admin, evaluator1, evaluator2};
        const std::string aliceGenesis = executeIssuance(tx,
                        organizationId,
                        admin,
                        voters,
                        aliceWallet,
                        20000,
                        "GENESIS",
                        "Genesis allocation: Alice",
                        "Founding educational allocation for the pilot cohort");
        const std::string bobGenesis = executeIssuance(tx,
                        organizationId,
                        admin,
                        voters,
                        bobWallet,
                        20000,
                        "GENESIS",
                        "Genesis allocation: Bob",
                        "Founding educational allocation for the pilot cohort");
        executeIssuance(tx,
                        organizationId,
                        admin,
                        voters,
                        treasuryWallet,
                        50000,
                        "GENESIS",
                        "Genesis allocation: Club treasury",
                        "Working balance for treasury asset acquisitions and pilot operations");
        for (const std::string& memberId : {alice, bob})
        {
            std::int64_t xpEventId = 0;
            application::XpService::appendEvent(
                tx,
                organizationId,
                memberId,
                300,
                0,
                "GENESIS",
                "Development genesis XP",
                "SEED",
                "",
                admin,
                &xpEventId);
            tx.execSqlSync(
                "INSERT INTO member_activations "
                "(organization_id, member_id, ledger_transaction_id, "
                " xp_event_id, dc_amount_minor, xp_amount) "
                "VALUES ($1, $2, $3, $4, 20000, 300)",
                organizationId,
                memberId,
                memberId == alice ? aliceGenesis : bobGenesis,
                xpEventId);
        }
        for (const std::string& memberId : {admin, evaluator1, evaluator2})
        {
            application::XpService::appendEvent(tx,
                                                organizationId,
                                                memberId,
                                                300,
                                                0,
                                                "EDUCATIONAL",
                                                "Development seed XP",
                                                "SEED",
                                                "",
                                                admin);
        }

        auto envelope = tx.execSqlSync(
            "INSERT INTO monetary_proposals "
            "(organization_id, kind, category, status, title, rationale, "
            " financial_impact, supply_change, purchasing_power_impact, amount, "
            " proposer_member_id, decided_at, effective_date) "
            "VALUES ($1, 'ISSUANCE_ENVELOPE', 'EDUCATIONAL_REWARD', 'APPROVED', "
            " 'Term 1 educational reward envelope', "
            " 'Pre-authorised rewards for reviewed educational contributions', "
            " 'Up to 300 DC of new issuance within the term', "
            " 'At most 300 DC', 'Monitored monthly by the DMC', 30000, $2, now(), current_date) "
            "RETURNING id::text",
            organizationId,
            admin);
        const std::string envelopeId = one(envelope, "id", "seed envelope");
        for (const auto& voterId : voters)
        {
            tx.execSqlSync(
                "INSERT INTO governance_votes "
                "(organization_id, proposal_id, voter_id, vote, reason) "
                "VALUES ($1, $2, $3, 'APPROVE', 'Pilot term reward envelope')",
                organizationId,
                envelopeId,
                voterId);
        }

        auto bounty = tx.execSqlSync(
            "INSERT INTO bounties "
            "(organization_id, title, description, objective, deliverables, "
            " acceptance_criteria, category, difficulty, reward_min, reward_max, "
            " deadline, reviewer_id, envelope_id, status, rubric, created_by) "
            "VALUES ($1, $2, $3, $4, $5, $6, 'PROGRAMMING', 'STANDARD', 500, 2000, "
            " now() + interval '30 days', $7, $8, 'OPEN', $9::jsonb, $7) "
            "RETURNING id::text",
            organizationId,
            "Fix and document the club attendance form",
            "The current attendance form loses entries when the page is refreshed.",
            "Make attendance capture reliable and explain the fix.",
            "Pull request, tests, and a short written explanation.",
            "Fix reproduces as resolved, tests pass, and the explanation is accurate.",
            evaluator1,
            envelopeId,
            R"({"criteria":[{"name":"Functional correctness","weight":30},{"name":"Technical understanding","weight":25},{"name":"Testing","weight":20},{"name":"Maintainability","weight":15},{"name":"Collaboration","weight":10}]})");
        summary["bounty_id"] = one(bounty, "id", "seed bounty");

        auto market = tx.execSqlSync(
            "INSERT INTO markets "
            "(organization_id, code, title, category, unit, reference_usd_cents) "
            "VALUES ($1, 'usb-c-cable-1m', 'USB-C cable, 1 m, new', "
            " 'Computer peripherals', 'cable', 899) RETURNING id::text",
            organizationId);
        const std::string marketId = one(market, "id", "seed market");

        auto basket = tx.execSqlSync(
            "INSERT INTO index_baskets "
            "(organization_id, version, name, created_by) "
            "VALUES ($1, 1, 'Pilot reference basket', $2) RETURNING id::text",
            organizationId,
            admin);
        const std::string basketId = one(basket, "id", "seed basket");
        tx.execSqlSync(
            "INSERT INTO index_basket_items "
            "(basket_id, market_id, weight_bps, reference_usd_cents) "
            "VALUES ($1, $2, 10000, 899)",
            basketId,
            marketId);

        tx.execSqlSync(
            "INSERT INTO market_holdings (organization_id, market_id, member_id, quantity) "
            "VALUES ($1, $2, $3, 20)",
            organizationId,
            marketId,
            treasuryMember);
        tx.execSqlSync(
            "UPDATE market_holdings SET quantity = quantity - 10 "
            "WHERE market_id = $1 AND member_id = $2",
            marketId,
            treasuryMember);
        auto order = tx.execSqlSync(
            "INSERT INTO orders "
            "(organization_id, market_id, member_id, wallet_id, side, price, quantity, remaining) "
            "VALUES ($1, $2, $3, $4, 'SELL', 900, 10, 10) RETURNING id::text",
            organizationId,
            marketId,
            treasuryMember,
            treasuryWallet);
        summary["market_id"] = marketId;

        Json::Value orderPayload;
        orderPayload["market_id"] = marketId;
        orderPayload["order_id"] = one(order, "id", "seed order");
        orderPayload["side"] = "SELL";
        orderPayload["price"] = 900;
        orderPayload["quantity"] = 10;
        orderPayload["actor"] = "seed/treasury";
        appendAuditEvent(tx,
                         organizationId,
                         admin,
                         "TREASURY_ORDER_PLACED",
                         "order",
                         one(order, "id", "seed order"),
                         orderPayload);

        auto asset = tx.execSqlSync(
            "INSERT INTO assets "
            "(organization_id, name, description, category, condition_grade, "
            " custodian, location, acquisition_cost_usd_cents, "
            " fair_market_value_usd_cents, liquidation_value_usd_cents, status) "
            "VALUES ($1, 'Keychron K2 mechanical keyboard', "
            " 'Used, UK ISO layout, minor shine on keycaps.', 'Computer hardware', "
            " 'USED_GOOD', 'Club Administrator', 'Club room cabinet A', 0, 2500, 1500, "
            " 'IN_INVENTORY') RETURNING id::text",
            organizationId);
        const std::string assetId = one(asset, "id", "seed asset");
        tx.execSqlSync(
            "INSERT INTO inventory_movements "
            "(organization_id, asset_id, to_owner_member_id, movement_type, notes) "
            "VALUES ($1, $2, $3, 'ACQUISITION', 'Founding donation recorded for the pilot')",
            organizationId,
            assetId,
            treasuryMember);

        auto auction = tx.execSqlSync(
            "INSERT INTO auctions "
            "(organization_id, asset_id, reserve_price, min_increment, ends_at, created_by) "
            "VALUES ($1, $2, 1500, 100, now() + interval '7 days', $3) RETURNING id::text",
            organizationId,
            assetId,
            admin);
        summary["auction_id"] = one(auction, "id", "seed auction");

        tx.execSqlSync(
            "INSERT INTO disclosures "
            "(organization_id, version, title, body, created_by) "
            "VALUES ($1, 1, 'What DevCoin is', $2, $3)",
            organizationId,
            "DevCoin is an internally issued educational reward currency. It is not "
            "legal tender, a security, a deposit, or a promise of redemption. Its "
            "purchasing power floats and is reported indicatively from settled trades.",
            admin);

        Json::Value orgPayload;
        orgPayload["slug"] = "developers-club";
        orgPayload["profile"] = "LIVE";
        appendAuditEvent(tx,
                         organizationId,
                         admin,
                         "ORGANIZATION_SEEDED",
                         "organization",
                         organizationId,
                         orgPayload);

        summary["seeded"] = true;
        summary["organization_id"] = organizationId;
        summary["market_id"] = marketId;
        summary["envelope_id"] = envelopeId;
        summary["accounts"] =
            "admin / evaluator1 / evaluator2 / alice / bob";
        summary["passwords"] =
            "ChangeMe!Admin1, ChangeMe!Eval1, ChangeMe!Eval2, "
            "ChangeMe!Alice1, ChangeMe!Bob1";
        return summary;
    });
}

}  // namespace dcms::infrastructure
