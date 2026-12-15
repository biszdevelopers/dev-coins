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
#include "infrastructure/database/repositories/DevelopmentSeedRepository.h"

namespace dcms::infrastructure {
namespace {

std::string one(const dcms::infrastructure::Rows& result,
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
    auto result = infrastructure::repositories::DevelopmentSeedRepository::insertMembers(tx, organizationId, username, displayName, hash, status, isSystem);
    return one(result, "id", "member " + username);
}

void grantRole(infrastructure::Transaction& tx,
               const std::string& memberId,
               const std::string& role,
               const std::string& grantedBy)
{
    infrastructure::repositories::DevelopmentSeedRepository::insertMemberRoles(tx, memberId, role, grantedBy);
}

std::string createWallet(infrastructure::Transaction& tx,
                         const std::string& organizationId,
                         const std::string& kind,
                         const std::string& ownerMemberId)
{
    auto result = infrastructure::repositories::DevelopmentSeedRepository::insertWallets(tx, organizationId, ownerMemberId, kind);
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

    auto proposal = infrastructure::repositories::DevelopmentSeedRepository::insertMonetaryProposals(tx, organizationId, category, title, rationale, "Initial development seed allocation", "Increases outstanding DC by " + std::to_string(amount) + " minor units", "Not measured for seed data", amount, recipientWallet, adminId, transactionId);
    const std::string proposalId = one(proposal, "id", "seed proposal");
    for (const auto& voterId : voterIds)
    {
        infrastructure::repositories::DevelopmentSeedRepository::insertGovernanceVotes(tx, organizationId, proposalId, voterId);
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
        auto existing = infrastructure::repositories::DevelopmentSeedRepository::selectOrganizations(tx);
        if (!existing.empty())
        {
            summary["seeded"] = false;
            summary["message"] = "Developers' Club organisation already exists";
            return summary;
        }

        auto organization = infrastructure::repositories::DevelopmentSeedRepository::insertOrganizations(tx);
        const std::string organizationId =
            one(organization, "id", "organization");
        infrastructure::repositories::DevelopmentSeedRepository::insertOrganizationSettings(tx, organizationId);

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
        infrastructure::repositories::DevelopmentSeedRepository::insertMemberRoles2(tx, treasuryMember);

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
            infrastructure::repositories::DevelopmentSeedRepository::insertMemberActivations(tx, organizationId, memberId, memberId == alice ? aliceGenesis : bobGenesis, xpEventId);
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

        auto envelope = infrastructure::repositories::DevelopmentSeedRepository::insertMonetaryProposals2(tx, organizationId, admin);
        const std::string envelopeId = one(envelope, "id", "seed envelope");
        for (const auto& voterId : voters)
        {
            infrastructure::repositories::DevelopmentSeedRepository::insertGovernanceVotes2(tx, organizationId, envelopeId, voterId);
        }

        auto bounty = infrastructure::repositories::DevelopmentSeedRepository::insertBounties(tx, organizationId, "Fix and document the club attendance form", "The current attendance form loses entries when the page is refreshed.", "Make attendance capture reliable and explain the fix.", "Pull request, tests, and a short written explanation.", "Fix reproduces as resolved, tests pass, and the explanation is accurate.", evaluator1, envelopeId, R"({"criteria":[{"name":"Functional correctness","weight":30},{"name":"Technical understanding","weight":25},{"name":"Testing","weight":20},{"name":"Maintainability","weight":15},{"name":"Collaboration","weight":10}]})");
        summary["bounty_id"] = one(bounty, "id", "seed bounty");

        auto market = infrastructure::repositories::DevelopmentSeedRepository::insertMarkets(tx, organizationId);
        const std::string marketId = one(market, "id", "seed market");

        auto basket = infrastructure::repositories::DevelopmentSeedRepository::insertIndexBaskets(tx, organizationId, admin);
        const std::string basketId = one(basket, "id", "seed basket");
        infrastructure::repositories::DevelopmentSeedRepository::insertIndexBasketItems(tx, basketId, marketId);

        infrastructure::repositories::DevelopmentSeedRepository::insertMarketHoldings(tx, organizationId, marketId, treasuryMember);
        infrastructure::repositories::DevelopmentSeedRepository::updateMarketHoldings(tx, marketId, treasuryMember);
        auto order = infrastructure::repositories::DevelopmentSeedRepository::insertOrders(tx, organizationId, marketId, treasuryMember, treasuryWallet);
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

        auto asset = infrastructure::repositories::DevelopmentSeedRepository::insertAssets(tx, organizationId);
        const std::string assetId = one(asset, "id", "seed asset");
        infrastructure::repositories::DevelopmentSeedRepository::insertInventoryMovements(tx, organizationId, assetId, treasuryMember);

        auto auction = infrastructure::repositories::DevelopmentSeedRepository::insertAuctions(tx, organizationId, assetId, admin);
        summary["auction_id"] = one(auction, "id", "seed auction");

        infrastructure::repositories::DevelopmentSeedRepository::insertDisclosures(tx, organizationId, "DevCoin is an internally issued educational reward currency. It is not "
            "legal tender, a security, a deposit, or a promise of redemption. Its "
            "purchasing power floats and is reported indicatively from settled trades.", admin);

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
