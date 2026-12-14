#include "infrastructure/database/ClassroomSeed.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "infrastructure/security/Security.h"

namespace dcms::infrastructure {
namespace {

std::string requireOne(const drogon::orm::Result& result,
                       const std::string& column,
                       const std::string& context)
{
    if (result.empty())
        throw std::runtime_error("classroom: missing result for " + context);
    return result[0][column].as<std::string>();
}

std::string createMember(infrastructure::Transaction& tx,
                         const std::string& organizationId,
                         const std::string& username,
                         const std::string& displayName,
                         const std::string& password,
                         const std::string& status,
                         bool system,
                         const std::vector<std::string>& roles,
                         const std::string& grantedBy)
{
    auto member = tx.execSqlSync(
        "INSERT INTO members "
        "(organization_id, username, display_name, password_hash, status, is_system) "
        "VALUES ($1, $2, $3, $4, $5, $6) RETURNING id::text",
        organizationId,
        username,
        displayName,
        password.empty() ? "" : hashPassword(password),
        status,
        system);
    const std::string memberId = requireOne(member, "id", "member " + username);
    for (const auto& role : roles)
    {
        tx.execSqlSync(
            "INSERT INTO member_roles (member_id, role_code, granted_by) "
            "VALUES ($1, $2, NULLIF($3, '')::uuid) ON CONFLICT DO NOTHING",
            memberId,
            role,
            grantedBy);
    }
    return memberId;
}

std::string wallet(infrastructure::Transaction& tx,
                   const std::string& organizationId,
                   const std::string& kind,
                   const std::string& ownerId)
{
    auto result = tx.execSqlSync(
        "INSERT INTO wallets (organization_id, owner_member_id, kind) "
        "VALUES ($1, NULLIF($2, '')::uuid, $3) RETURNING id::text",
        organizationId,
        ownerId,
        kind);
    return requireOne(result, "id", "wallet " + kind);
}

void simulateIssuance(infrastructure::Transaction& tx,
                      const std::string& organizationId,
                      const std::string& actorId,
                      const std::string& recipientWallet,
                      std::int64_t amount,
                      const std::string& title)
{
    const std::string issuanceWallet =
        application::systemWalletId(tx, organizationId, "ISSUANCE_CONTROL");
    const std::string transactionId = application::postLedgerTransaction(
        tx,
        {organizationId,
         "ISSUANCE",
         title,
         "CLASSROOM_GENESIS",
         "",
         actorId,
         {{issuanceWallet, -amount}, {recipientWallet, amount}}});

    auto proposal = tx.execSqlSync(
        "INSERT INTO monetary_proposals "
        "(organization_id, kind, category, status, title, rationale, "
        " financial_impact, supply_change, purchasing_power_impact, amount, "
        " recipient_wallet_id, proposer_member_id, decided_at, "
        " executed_transaction_id, effective_date) "
        "VALUES ($1, 'ISSUANCE', 'GENESIS', 'EXECUTED', $2, "
        "        'Simulated classroom genesis allocation', "
        "        'Simulation only', 'Simulated supply increase', "
        "        'Simulation only', $3, $4, $5, now(), $6, current_date) "
        "RETURNING id::text",
        organizationId,
        title,
        amount,
        recipientWallet,
        actorId,
        transactionId);
    const std::string proposalId = requireOne(proposal, "id", "proposal");
    tx.execSqlSync(
        "INSERT INTO governance_votes "
        "(organization_id, proposal_id, voter_id, vote, reason) "
        "VALUES ($1, $2, $3, 'APPROVE', 'Simulated classroom setup')",
        organizationId,
        proposalId,
        actorId);

    Json::Value payload;
    payload["proposal_id"] = proposalId;
    payload["transaction_id"] = transactionId;
    payload["amount"] = static_cast<Json::Int64>(amount);
    payload["simulated"] = true;
    appendAuditEvent(tx,
                     organizationId,
                     actorId,
                     "CLASSROOM_GENESIS_ISSUED",
                     "monetary_proposal",
                     proposalId,
                     payload);
}

}  // namespace

Json::Value createClassroomOrganization(const Config& config,
                                        const std::string& slug,
                                        const std::string& name)
{
    if (slug.size() < 3 || slug.size() > 40)
        throw std::runtime_error("classroom slug must be 3-40 characters");
    for (char c : slug)
    {
        if (!(std::islower(static_cast<unsigned char>(c)) ||
              std::isdigit(static_cast<unsigned char>(c)) || c == '-'))
            throw std::runtime_error(
                "classroom slug may contain lowercase letters, digits and '-'");
    }
    if (name.empty() || name.size() > 120)
        throw std::runtime_error("classroom name must be 1-120 characters");

    Database::initialize(config);

    const std::string teacherPassword = randomHex(12);
    const std::string studentPassword = randomHex(12);

    auto summary = inTransaction([&](infrastructure::Transaction& tx) {
        auto duplicate = tx.execSqlSync(
            "SELECT 1 FROM organizations WHERE slug = $1", slug);
        if (!duplicate.empty())
            throw std::runtime_error("organisation slug already exists");

        auto organization = tx.execSqlSync(
            "INSERT INTO organizations (slug, name, deployment_profile) "
            "VALUES ($1, $2, 'GAME_SIMULATION') RETURNING id::text",
            slug,
            name);
        const std::string organizationId =
            requireOne(organization, "id", "organisation");
        tx.execSqlSync(
            "INSERT INTO organization_settings "
            "(organization_id, procurement_budget_usd_cents, "
            " opening_reference_usd_cents_per_dc, opening_reference_evidence, "
            " index_min_trades, index_min_categories, index_min_members) "
            "VALUES ($1, 0, 100, "
            " 'Simulation-only classroom opening reference', 2, 1, 2)",
            organizationId);

        const std::string treasuryMember = createMember(
            tx,
            organizationId,
            "__treasury__",
            "Classroom Treasury",
            "",
            "SYSTEM",
            true,
            {"MEMBER"},
            "");
        const std::string treasuryWallet =
            wallet(tx, organizationId, "TREASURY", "");
        wallet(tx, organizationId, "ESCROW", "");
        wallet(tx, organizationId, "ISSUANCE_CONTROL", "");
        wallet(tx, organizationId, "RETIREMENT_CONTROL", "");

        const std::string teacher = createMember(tx,
                                                 organizationId,
                                                 "teacher",
                                                 "Classroom Teacher",
                                                 teacherPassword,
                                                 "ACTIVE",
                                                 false,
                                                 {"MEMBER",
                                                  "ADMIN",
                                                  "DMC_MEMBER",
                                                  "EVALUATOR",
                                                  "MARKET_ADMIN",
                                                  "BOUNTY_REVIEWER",
                                                  "AUDITOR"},
                                                 "");
        const std::string teacherWallet =
            wallet(tx, organizationId, "MEMBER", teacher);

        const std::string student = createMember(tx,
                                                 organizationId,
                                                 "student1",
                                                 "Demo Student",
                                                 studentPassword,
                                                 "ACTIVE",
                                                 false,
                                                 {"MEMBER"},
                                                 teacher);
        const std::string studentWallet =
            wallet(tx, organizationId, "MEMBER", student);

        simulateIssuance(tx,
                         organizationId,
                         teacher,
                         teacherWallet,
                         50000,
                         "Classroom teacher simulated working balance");
        simulateIssuance(tx,
                         organizationId,
                         teacher,
                         studentWallet,
                         10000,
                         "Classroom demo student simulated allocation");

        auto market = tx.execSqlSync(
            "INSERT INTO markets "
            "(organization_id, code, title, category, unit, reference_usd_cents) "
            "VALUES ($1, 'sim-notebook', 'Simulated notebook', 'Stationery', "
            "        'notebook', 500) RETURNING id::text",
            organizationId);
        const std::string marketId = requireOne(market, "id", "market");
        tx.execSqlSync(
            "INSERT INTO market_holdings "
            "(organization_id, market_id, member_id, quantity) "
            "VALUES ($1, $2, $3, 0)",
            organizationId,
            marketId,
            treasuryMember);
        tx.execSqlSync(
            "INSERT INTO orders "
            "(organization_id, market_id, member_id, wallet_id, side, price, quantity, remaining) "
            "VALUES ($1, $2, $3, $4, 'SELL', 500, 5, 5)",
            organizationId,
            marketId,
            treasuryMember,
            treasuryWallet);
        tx.execSqlSync(
            "INSERT INTO disclosures "
            "(organization_id, version, title, body, created_by) "
            "VALUES ($1, 1, 'Simulation notice', $2, $3)",
            organizationId,
            "This classroom economy is a simulation. Its currency, goods and "
            "transactions are fictional and do not represent money or property.",
            teacher);

        Json::Value payload;
        payload["slug"] = slug;
        payload["profile"] = "GAME_SIMULATION";
        appendAuditEvent(tx,
                         organizationId,
                         teacher,
                         "CLASSROOM_CREATED",
                         "organization",
                         organizationId,
                         payload);

        Json::Value summary;
        summary["created"] = true;
        summary["organization_id"] = organizationId;
        summary["slug"] = slug;
        summary["name"] = name;
        summary["deployment_profile"] = "GAME_SIMULATION";
        summary["market_id"] = marketId;
        summary["teacher_username"] = "teacher";
        summary["teacher_password"] = teacherPassword;
        summary["student_username"] = "student1";
        summary["student_password"] = studentPassword;
        summary["warning"] =
            "One-time generated passwords. Store them securely and change them.";
        return summary;
    });
    return summary;
}

}  // namespace dcms::infrastructure
