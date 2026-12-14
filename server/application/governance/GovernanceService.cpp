#include "application/governance/GovernanceService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Field.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/auth/AuthContext.h"
#include "application/ledger/LedgerService.h"
#include "domain/governance/Voting.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

using drogon::orm::Field;
using drogon::orm::Row;
using infrastructure::Transaction;
using infrastructure::Database;

const std::set<std::string> kProposalKinds = {
    "ISSUANCE", "ISSUANCE_ENVELOPE", "RETIREMENT", "ASSET_ACQUISITION"};
const std::set<std::string> kProposalCategories = {
    "GENESIS",           "EDUCATIONAL_REWARD", "PROJECT_CONTRIBUTION",
    "ASSET_ACQUISITION", "MONETARY_POLICY",    "RETIREMENT",
    "EXTRAORDINARY"};
const std::set<std::string> kProposalStatuses = {
    "OPEN", "SCHEDULED", "APPROVED", "REJECTED", "EXECUTED", "CANCELLED"};

bool needsEvaluatorSeats(const std::string& category)
{
    return category == "MONETARY_POLICY" || category == "EXTRAORDINARY";
}
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");

struct ProposalSettings
{
    int quorumBps{5001};
    int issuanceThresholdBps{5001};
    int extraordinaryThresholdBps{6666};
    int retirementThresholdBps{6666};
};

struct LockedProposal
{
    std::string id;
    std::string kind;
    std::string category;
    std::string status;
    std::string title;
    std::string recipientWalletId;
    std::string proposerMemberId;
    std::int64_t amount{0};
    bool votingStarted{true};
    bool votingClosed{false};
    bool effectiveReached{true};
};

struct LoadedVotes
{
    std::vector<domain::CastVote> casts;
    Json::Value items{Json::arrayValue};

    bool contains(const std::string& voterId) const
    {
        return std::any_of(casts.begin(),
                           casts.end(),
                           [&](const domain::CastVote& vote) {
                               return vote.voterId == voterId;
                           });
    }
};

void requireDmcMemberWithMfa(const AuthContext& context)
{
    web::requireRole(context, "DMC_MEMBER");
    web::requireVerifiedMfa(context);
}

void requireUuid(const std::string& value, const std::string& field)
{
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return;
    bool valid = value.size() == 36;
    for (std::size_t index = 0; valid && index < value.size(); ++index)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
            valid = value[index] == '-';
        else
            valid = std::isxdigit(
                        static_cast<unsigned char>(value[index])) != 0;
    }
    if (!valid)
        throw web::ApiError(400,
                            "INVALID_PARAMETER",
                            field + " must be a UUID");
}

void validateStatusFilter(const std::string& status)
{
    if (!status.empty() && kProposalStatuses.find(status) ==
                               kProposalStatuses.end())
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "status is not a valid proposal status");
}

Json::Value money(std::int64_t amount)
{
    return Json::Value(static_cast<Json::Int64>(amount));
}

Json::Value nullableText(const Field& field)
{
    if (field.isNull())
        return Json::Value::null;
    return Json::Value(field.as<std::string>());
}

std::string proposalSelect()
{
    std::string sql =
        "SELECT p.id::text AS id, p.kind, p.category, p.status, p.title, "
        "p.rationale, p.financial_impact, p.supply_change, "
        "p.purchasing_power_impact, p.amount, p.envelope_consumed, "
        "p.recipient_wallet_id::text AS recipient_wallet_id, "
        "recipient.username AS recipient_username, "
        "p.proposer_member_id::text AS proposer_member_id, "
        "proposer.username AS proposer_username, "
        "p.executed_transaction_id::text AS executed_transaction_id, "
        "to_char(p.effective_date, 'YYYY-MM-DD') AS effective_date, ";
    sql += web::sqlUtc("p.voting_starts_at");
    sql += " AS voting_starts_at, ";
    sql += web::sqlUtc("p.voting_ends_at");
    sql += " AS voting_ends_at, ";
    sql += web::sqlUtc("p.effective_at");
    sql += " AS effective_at, p.decision_note, "
           "(p.voting_starts_at <= now()) AS voting_started, "
           "(p.voting_ends_at > now()) AS voting_open, ";
    sql += web::sqlUtc("p.created_at");
    sql += " AS created_at, ";
    sql += web::sqlUtc("p.decided_at");
    sql += " AS decided_at ";
    sql +=
        "FROM monetary_proposals p "
        "JOIN members proposer ON proposer.id = p.proposer_member_id "
        "  AND proposer.organization_id = p.organization_id "
        "LEFT JOIN wallets rw ON rw.id = p.recipient_wallet_id "
        "  AND rw.organization_id = p.organization_id "
        "LEFT JOIN members recipient ON recipient.id = rw.owner_member_id "
        "  AND recipient.organization_id = p.organization_id ";
    return sql;
}

Json::Value proposalJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["category"] = row["category"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["rationale"] = row["rationale"].as<std::string>();
    item["financial_impact"] = row["financial_impact"].as<std::string>();
    item["supply_change"] = row["supply_change"].as<std::string>();
    item["purchasing_power_impact"] =
        row["purchasing_power_impact"].as<std::string>();

    const auto& amount = row["amount"];
    const auto& consumed = row["envelope_consumed"];
    if (amount.isNull())
    {
        item["amount"] = Json::Value::null;
        item["envelope_limit"] = Json::Value::null;
        item["envelope_remaining"] = Json::Value::null;
    }
    else
    {
        const std::int64_t limit = amount.as<std::int64_t>();
        const std::int64_t used = consumed.as<std::int64_t>();
        item["amount"] = money(limit);
        if (row["kind"].as<std::string>() == "ISSUANCE_ENVELOPE")
        {
            item["envelope_limit"] = money(limit);
            item["envelope_remaining"] =
                money(std::max<std::int64_t>(0, limit - used));
        }
        else
        {
            item["envelope_limit"] = Json::Value::null;
            item["envelope_remaining"] = Json::Value::null;
        }
    }
    item["envelope_consumed"] = money(consumed.as<std::int64_t>());
    item["recipient_wallet_id"] = nullableText(row["recipient_wallet_id"]);
    item["recipient_username"] = nullableText(row["recipient_username"]);
    item["proposer_member_id"] =
        row["proposer_member_id"].as<std::string>();
    item["proposer_username"] = row["proposer_username"].as<std::string>();
    item["executed_transaction_id"] =
        nullableText(row["executed_transaction_id"]);
    item["effective_date"] = nullableText(row["effective_date"]);
    item["voting_starts_at"] = nullableText(row["voting_starts_at"]);
    item["voting_ends_at"] = nullableText(row["voting_ends_at"]);
    item["effective_at"] = nullableText(row["effective_at"]);
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["created_at"] = nullableText(row["created_at"]);
    item["decided_at"] = nullableText(row["decided_at"]);
    return item;
}

ProposalSettings loadSettings(Transaction& transaction,
                              const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT quorum_bps, issuance_threshold_bps, "
        "extraordinary_threshold_bps, retirement_threshold_bps "
        "FROM organization_settings WHERE organization_id = $1",
        organizationId);
    if (rows.empty())
        throw std::runtime_error("organization settings not found");
    ProposalSettings settings;
    settings.quorumBps = rows[0]["quorum_bps"].as<int>();
    settings.issuanceThresholdBps =
        rows[0]["issuance_threshold_bps"].as<int>();
    settings.extraordinaryThresholdBps =
        rows[0]["extraordinary_threshold_bps"].as<int>();
    settings.retirementThresholdBps =
        rows[0]["retirement_threshold_bps"].as<int>();
    return settings;
}

int approvalThresholdBps(const std::string& kind,
                         const std::string& category,
                         const ProposalSettings& settings)
{
    if (kind == "RETIREMENT")
        return settings.retirementThresholdBps;
    if (category == "EXTRAORDINARY")
        return settings.extraordinaryThresholdBps;
    return settings.issuanceThresholdBps;
}

std::vector<domain::EligibleVoter> loadEligibleVoters(
    Transaction& transaction,
    const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT m.id::text AS member_id, "
        "EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
        "        AND r.role_code = 'EVALUATOR') AS is_evaluator "
        "FROM members m "
        "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' "
        "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
        "            AND r.role_code = 'DMC_MEMBER') "
        "ORDER BY m.id",
        organizationId);

    std::vector<domain::EligibleVoter> voters;
    voters.reserve(rows.size());
    for (const auto& row : rows)
    {
        domain::EligibleVoter voter;
        voter.memberId = row["member_id"].as<std::string>();
        voter.isDmcMember = true;
        voter.isEvaluator = row["is_evaluator"].as<bool>();
        voters.push_back(std::move(voter));
    }
    return voters;
}

domain::VoteChoice parseVoteChoice(const std::string& value)
{
    if (value == "APPROVE")
        return domain::VoteChoice::Approve;
    if (value == "REJECT")
        return domain::VoteChoice::Reject;
    if (value == "ABSTAIN")
        return domain::VoteChoice::Abstain;
    if (value == "RECUSE")
        return domain::VoteChoice::Recuse;
    throw web::ApiError(
        400,
        "INVALID_FIELD",
        "vote must be APPROVE, REJECT, ABSTAIN or RECUSE");
}

LoadedVotes loadVotes(Transaction& transaction,
                      const std::string& organizationId,
                      const std::string& proposalId)
{
    std::string sql =
        "SELECT v.voter_id::text AS voter_id, m.username AS voter_username, "
        "v.vote, v.reason, v.conflict_disclosed, ";
    sql += web::sqlUtc("v.created_at");
    sql += " AS created_at ";
    sql +=
        "FROM governance_votes v "
        "JOIN members m ON m.id = v.voter_id "
        "  AND m.organization_id = v.organization_id "
        "WHERE v.organization_id = $1 AND v.proposal_id = $2 "
        "ORDER BY v.created_at ASC";

    auto rows = transaction.execSqlSync(sql, organizationId, proposalId);
    LoadedVotes votes;
    for (const auto& row : rows)
    {
        domain::CastVote cast;
        cast.voterId = row["voter_id"].as<std::string>();
        cast.choice = parseVoteChoice(row["vote"].as<std::string>());
        votes.casts.push_back(cast);

        Json::Value item;
        item["voter_id"] = cast.voterId;
        item["voter_username"] = row["voter_username"].as<std::string>();
        item["vote"] = row["vote"].as<std::string>();
        item["reason"] = row["reason"].as<std::string>();
        item["conflict_disclosed"] =
            row["conflict_disclosed"].as<bool>();
        item["created_at"] = nullableText(row["created_at"]);
        votes.items.append(item);
    }
    return votes;
}

Json::Value tallyJson(const domain::VotingResult& result,
                      const ProposalSettings& settings,
                      int thresholdBps)
{
    Json::Value tally;
    tally["eligible_dmc_members"] = result.eligibleDmcMembers;
    tally["recused_members"] = result.recusedMembers;
    tally["participating_members"] = result.participatingMembers;
    tally["approvals"] = result.approvals;
    tally["rejections"] = result.rejections;
    tally["abstentions"] = result.abstentions;
    tally["participating_evaluators"] = result.participatingEvaluators;
    tally["evaluator_count"] = result.evaluatorCount;
    tally["evaluator_approvals"] = result.evaluatorApprovals;
    tally["evaluator_seats_sufficient"] = result.evaluatorSeatsSufficient;
    tally["approval_ratio_bps"] = result.approvalRatioBps;
    tally["quorum_bps"] = settings.quorumBps;
    tally["approval_threshold_bps"] = thresholdBps;
    tally["participation_quorum_met"] = result.participationQuorumMet;
    tally["quorum_met"] = result.quorumMet;
    tally["evaluator_requirement_met"] = result.evaluatorRequirementMet;
    tally["approved"] = result.approved;
    tally["rejected"] = result.rejected;
    return tally;
}

Json::Value thresholdsJson(const ProposalSettings& settings, int thresholdBps)
{
    Json::Value thresholds;
    thresholds["quorum_bps"] = settings.quorumBps;
    thresholds["approval_threshold_bps"] = thresholdBps;
    thresholds["issuance_threshold_bps"] = settings.issuanceThresholdBps;
    thresholds["extraordinary_threshold_bps"] =
        settings.extraordinaryThresholdBps;
    thresholds["retirement_threshold_bps"] =
        settings.retirementThresholdBps;
    thresholds["require_evaluator_for_quorum"] = true;
    thresholds["require_all_evaluators_approval"] = false;
    return thresholds;
}

LockedProposal lockProposal(Transaction& transaction,
                            const std::string& organizationId,
                            const std::string& proposalId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text AS id, kind, category, status, title, amount, "
        "recipient_wallet_id::text AS recipient_wallet_id, "
        "proposer_member_id::text AS proposer_member_id, "
        "(voting_starts_at <= now()) AS voting_started, "
        "(voting_ends_at <= now()) AS voting_closed, "
        "(effective_at <= now()) AS effective_reached "
        "FROM monetary_proposals "
        "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        proposalId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "PROPOSAL_NOT_FOUND", "Proposal not found");

    LockedProposal proposal;
    proposal.id = rows[0]["id"].as<std::string>();
    proposal.kind = rows[0]["kind"].as<std::string>();
    proposal.category = rows[0]["category"].as<std::string>();
    proposal.status = rows[0]["status"].as<std::string>();
    proposal.title = rows[0]["title"].as<std::string>();
    proposal.recipientWalletId =
        rows[0]["recipient_wallet_id"].isNull()
            ? ""
            : rows[0]["recipient_wallet_id"].as<std::string>();
    proposal.amount = rows[0]["amount"].isNull()
                          ? 0
                          : rows[0]["amount"].as<std::int64_t>();
    proposal.proposerMemberId =
        rows[0]["proposer_member_id"].as<std::string>();
    proposal.votingStarted = rows[0]["voting_started"].as<bool>();
    proposal.votingClosed = rows[0]["voting_closed"].as<bool>();
    proposal.effectiveReached = rows[0]["effective_reached"].as<bool>();
    return proposal;
}

void markProposalExecuted(Transaction& transaction,
                          const std::string& organizationId,
                          const LockedProposal& proposal,
                          const std::string& ledgerTransactionId)
{
    auto updated = transaction.execSqlSync(
        "UPDATE monetary_proposals "
        "SET status = 'EXECUTED', decided_at = now(), "
        "    executed_transaction_id = $3 "
        "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
        proposal.id,
        organizationId,
        ledgerTransactionId);
    if (updated.empty())
        throw std::runtime_error("proposal execution update failed");
}

void auditProposalEvent(Transaction& transaction,
                        const AuthContext& context,
                        const std::string& eventType,
                        const LockedProposal& proposal,
                        Json::Value payload)
{
    payload["proposal_id"] = proposal.id;
    payload["kind"] = proposal.kind;
    payload["category"] = proposal.category;
    payload["amount"] = money(proposal.amount);
    infrastructure::appendAuditEvent(transaction,
                                     context.member.organizationId,
                                     context.member.id,
                                     eventType,
                                     "monetary_proposal",
                                     proposal.id,
                                     payload);
}

std::string executeApprovedProposal(Transaction& transaction,
                                    const AuthContext& context,
                                    const LockedProposal& proposal)
{
    const std::string& organizationId = context.member.organizationId;

    if (proposal.kind == "ASSET_ACQUISITION")
    {
        auto updated = transaction.execSqlSync(
            "UPDATE monetary_proposals SET status = 'APPROVED', "
            "decided_at = now() WHERE id = $1 AND organization_id = $2 "
            "RETURNING id::text",
            proposal.id,
            organizationId);
        if (updated.empty())
            throw std::runtime_error("acquisition approval update failed");
        Json::Value payload;
        auditProposalEvent(transaction,
                           context,
                           "PROPOSAL_APPROVED_ASSET_ACQUISITION",
                           proposal,
                           payload);
        return "";
    }

    if (proposal.kind == "ISSUANCE_ENVELOPE")
    {
        auto updated = transaction.execSqlSync(
            "UPDATE monetary_proposals SET status = 'APPROVED', "
            "decided_at = now() WHERE id = $1 AND organization_id = $2 "
            "RETURNING id::text",
            proposal.id,
            organizationId);
        if (updated.empty())
            throw std::runtime_error("envelope approval update failed");

        Json::Value payload;
        auditProposalEvent(transaction,
                           context,
                           "PROPOSAL_APPROVED_ENVELOPE",
                           proposal,
                           payload);
        return "";
    }

    if (proposal.kind == "RETIREMENT")
    {
        const std::string treasuryWallet =
            systemWalletId(transaction, organizationId, "TREASURY");
        const std::string retirementWallet =
            systemWalletId(transaction, organizationId, "RETIREMENT_CONTROL");
        const std::int64_t treasuryBalance =
            lockedWalletBalance(transaction, organizationId, treasuryWallet);
        if (treasuryBalance < proposal.amount)
            throw web::ApiError(409,
                                "INSUFFICIENT_TREASURY",
                                "The treasury balance no longer covers this "
                                "retirement");

        LedgerTransactionSpec spec;
        spec.organizationId = organizationId;
        spec.kind = "RETIREMENT";
        spec.description = proposal.title;
        spec.referenceType = "MONETARY_PROPOSAL";
        spec.referenceId = proposal.id;
        spec.createdBy = context.member.id;
        spec.postings = {{treasuryWallet, -proposal.amount},
                         {retirementWallet, proposal.amount}};
        const std::string ledgerTransactionId =
            postLedgerTransaction(transaction, spec);

        markProposalExecuted(transaction,
                             organizationId,
                             proposal,
                             ledgerTransactionId);
        Json::Value payload;
        payload["transaction_id"] = ledgerTransactionId;
        auditProposalEvent(transaction,
                           context,
                           "PROPOSAL_APPROVED_EXECUTED",
                           proposal,
                           payload);
        return ledgerTransactionId;
    }

    if (proposal.recipientWalletId.empty())
        throw web::ApiError(409,
                            "RECIPIENT_WALLET_MISSING",
                            "The approved recipient no longer has a wallet");
    if (proposal.amount <= 0)
        throw std::runtime_error("approved issuance has no amount");

    const std::string issuanceWallet =
        systemWalletId(transaction, organizationId, "ISSUANCE_CONTROL");
    LedgerTransactionSpec spec;
    spec.organizationId = organizationId;
    spec.kind = "ISSUANCE";
    spec.description = proposal.title;
    spec.referenceType = "MONETARY_PROPOSAL";
    spec.referenceId = proposal.id;
    spec.createdBy = context.member.id;
    spec.postings = {{issuanceWallet, -proposal.amount},
                     {proposal.recipientWalletId, proposal.amount}};
    const std::string ledgerTransactionId =
        postLedgerTransaction(transaction, spec);

    markProposalExecuted(transaction,
                         organizationId,
                         proposal,
                         ledgerTransactionId);
    Json::Value payload;
    payload["transaction_id"] = ledgerTransactionId;
    payload["recipient_wallet_id"] = proposal.recipientWalletId;
    auditProposalEvent(transaction,
                       context,
                       "PROPOSAL_APPROVED_EXECUTED",
                       proposal,
                       payload);
    return ledgerTransactionId;
}

Json::Value loadProposalDetail(Transaction& transaction,
                               const AuthContext& context,
                               const std::string& proposalId)
{
    auto rows = transaction.execSqlSync(
        proposalSelect() +
            "WHERE p.organization_id = $1 AND p.id = $2",
        context.member.organizationId,
        proposalId);
    if (rows.empty())
        throw web::ApiError(404, "PROPOSAL_NOT_FOUND", "Proposal not found");

    const std::string kind = rows[0]["kind"].as<std::string>();
    const std::string category = rows[0]["category"].as<std::string>();
    const std::string status = rows[0]["status"].as<std::string>();

    const ProposalSettings settings =
        loadSettings(transaction, context.member.organizationId);
    const int thresholdBps =
        approvalThresholdBps(kind, category, settings);
    const LoadedVotes votes = loadVotes(transaction,
                                        context.member.organizationId,
                                        proposalId);
    const auto voters =
        loadEligibleVoters(transaction, context.member.organizationId);

    domain::VotingRules rules;
    rules.quorumBps = settings.quorumBps;
    rules.approvalBps = thresholdBps;
    rules.requireEvaluatorForQuorum = true;
    rules.requireAllEvaluatorsApproval = false;
    rules.minimumEvaluatorApprovals =
        needsEvaluatorSeats(category) ? 2 : 0;
    const domain::VotingResult result =
        domain::evaluateVotes(voters, votes.casts, rules);

    const bool hasVoted = votes.contains(context.member.id);
    Json::Value detail;
    detail["proposal"] = proposalJson(rows[0]);
    detail["votes"] = votes.items;
    detail["tally"] = tallyJson(result, settings, thresholdBps);
    detail["thresholds"] = thresholdsJson(settings, thresholdBps);
    detail["has_voted"] = hasVoted;
    detail["can_vote"] = status == "OPEN" &&
                         rows[0]["voting_started"].as<bool>() &&
                         rows[0]["voting_open"].as<bool>() &&
                         context.member.hasRole("DMC_MEMBER") &&
                         context.hasVerifiedMfa() && !hasVoted;
    return detail;
}

}  // namespace

Json::Value GovernanceService::listProposals(const AuthContext& context,
                                             const std::string& status,
                                             int limit,
                                             int offset)
{
    validateStatusFilter(status);

    auto rows = Database::client().execSqlSync(
        proposalSelect() +
            "WHERE p.organization_id = $1 "
            "AND ($2 = '' OR p.status = $2) "
            "ORDER BY p.created_at DESC LIMIT $3::int OFFSET $4::int",
        context.member.organizationId,
        status,
        limit,
        offset);

    Json::Value items{Json::arrayValue};
    for (const auto& row : rows)
        items.append(proposalJson(row));

    auto totals = Database::client().execSqlSync(
        "SELECT COUNT(*) AS total FROM monetary_proposals p "
        "WHERE p.organization_id = $1 AND ($2 = '' OR p.status = $2)",
        context.member.organizationId,
        status);

    Json::Value result;
    result["items"] = items;
    result["total"] = money(totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value GovernanceService::proposalDetail(const AuthContext& context,
                                              const std::string& proposalId)
{
    requireUuid(proposalId, "proposal id");
    return infrastructure::inTransaction([&](Transaction& transaction) {
        return loadProposalDetail(transaction, context, proposalId);
    });
}

Json::Value GovernanceService::createProposal(const AuthContext& context,
                                              const Json::Value& body)
{
    requireDmcMemberWithMfa(context);

    const std::string kind = web::requireString(body, "kind", 40);
    if (kProposalKinds.find(kind) == kProposalKinds.end())
        throw web::ApiError(400, "INVALID_FIELD", "kind is not allowed");
    const std::string category =
        web::requireString(body, "category", 40);
    if (kProposalCategories.find(category) == kProposalCategories.end())
        throw web::ApiError(400, "INVALID_FIELD", "category is not allowed");
    const std::int64_t amount = web::requireInt64(body, "amount", 1);
    if (amount > 1000000000000000LL)
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "amount exceeds the maximum supported value");
    const std::string title = web::requireString(body, "title", 200);
    const std::string rationale =
        web::requireString(body, "rationale", 20000);
    if (kind == "ASSET_ACQUISITION" && category != "ASSET_ACQUISITION")
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "ASSET_ACQUISITION proposals require the "
                            "ASSET_ACQUISITION category");
    if (kind != "ASSET_ACQUISITION" && category == "ASSET_ACQUISITION")
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "The ASSET_ACQUISITION category is reserved for "
                            "ASSET_ACQUISITION proposals");
    if (category == "GENESIS" && kind != "ISSUANCE")
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "GENESIS issuance must use the ISSUANCE kind");
    if (kind == "RETIREMENT" && category != "RETIREMENT" &&
        category != "EXTRAORDINARY")
        throw web::ApiError(400,
                            "INVALID_FIELD",
                            "RETIREMENT proposals require the RETIREMENT or "
                            "EXTRAORDINARY category");
    const std::string financialImpact =
        web::optionalString(body, "financial_impact");
    const std::string supplyChange =
        web::optionalString(body, "supply_change");
    const std::string purchasingPowerImpact =
        web::optionalString(body, "purchasing_power_impact");

    return infrastructure::inTransaction([&](Transaction& transaction) {
        if (needsEvaluatorSeats(category))
        {
            auto evaluators = transaction.execSqlSync(
                "SELECT COUNT(*) AS seats FROM members m "
                "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' "
                "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
                "            AND r.role_code = 'EVALUATOR')",
                context.member.organizationId);
            if (evaluators.empty() || evaluators[0]["seats"].as<int>() < 2)
                throw web::ApiError(
                    422,
                    "EVALUATOR_SEATS_REQUIRED",
                    "Constitutional proposals require two active evaluator seats");
        }
        if (category == "GENESIS")
        {
            auto existingGenesis = transaction.execSqlSync(
                "SELECT 1 FROM monetary_proposals "
                "WHERE organization_id = $1 AND category = 'GENESIS' "
                "AND status IN ('OPEN', 'APPROVED', 'EXECUTED') LIMIT 1",
                context.member.organizationId);
            if (!existingGenesis.empty())
                throw web::ApiError(
                    409,
                    "GENESIS_ALREADY_RECORDED",
                    "A genesis issuance already exists for this organization");
        }
        const bool needsRecipient =
            kind == "ISSUANCE" || kind == "ASSET_ACQUISITION";
        std::string recipientMemberId;
        std::string recipientWalletId;

        if (needsRecipient)
        {
            const std::string username =
                web::requireString(body, "recipient_username", 100);
            auto recipients = transaction.execSqlSync(
                "SELECT m.id::text AS member_id, w.id::text AS wallet_id "
                "FROM members m "
                "LEFT JOIN wallets w ON w.organization_id = m.organization_id "
                "  AND w.owner_member_id = m.id AND w.kind = 'MEMBER' "
                "WHERE m.organization_id = $1 "
                "  AND lower(m.username) = lower($2) "
                "  AND m.status = 'ACTIVE' AND m.is_system = false",
                context.member.organizationId,
                username);
            if (recipients.empty())
                throw web::ApiError(422,
                                    "RECIPIENT_NOT_ELIGIBLE",
                                    "recipient_username must identify an "
                                    "active member of this organisation");
            recipientMemberId =
                recipients[0]["member_id"].as<std::string>();
            if (recipients[0]["wallet_id"].isNull())
                throw web::ApiError(422,
                                    "RECIPIENT_WALLET_MISSING",
                                    "The recipient has no member wallet");
            recipientWalletId =
                recipients[0]["wallet_id"].as<std::string>();
        }
        else
        {
            if (!web::optionalString(body, "recipient_username").empty())
                throw web::ApiError(400,
                                    "RECIPIENT_NOT_ALLOWED",
                                    "recipient_username is not allowed for "
                                    "this proposal kind");
        }

        if (kind == "RETIREMENT")
        {
            auto treasury = transaction.execSqlSync(
                "SELECT balance FROM wallets "
                "WHERE organization_id = $1 AND kind = 'TREASURY' "
                "AND owner_member_id IS NULL",
                context.member.organizationId);
            if (treasury.empty())
                throw web::ApiError(409,
                                    "TREASURY_UNAVAILABLE",
                                    "The organisation has no treasury wallet");
            if (treasury[0]["balance"].as<std::int64_t>() < amount)
                throw web::ApiError(422,
                                    "INSUFFICIENT_TREASURY",
                                    "The retirement exceeds the current "
                                    "treasury balance");
        }

        const std::string votingStarts =
            web::optionalString(body, "voting_starts_at");
        const std::string votingEnds =
            web::optionalString(body, "voting_ends_at");
        const std::string effectiveAt =
            web::optionalString(body, "effective_at");
        for (const auto* value : {&votingStarts, &votingEnds, &effectiveAt})
        {
            if (!value->empty() &&
                !std::regex_match(*value, kIsoTimestampPattern))
                throw web::ApiError(422,
                                    "INVALID_FIELD",
                                    "date-time fields must use ISO 8601");
        }
        auto window = transaction.execSqlSync(
            "SELECT (COALESCE(NULLIF($1, '')::timestamptz, now() + interval '7 days') > now()) AS ends_future, "
            "       (COALESCE(NULLIF($2, '')::timestamptz, now()) >= COALESCE(NULLIF($3, '')::timestamptz, now())) AS effective_ok, "
            "       (COALESCE(NULLIF($3, '')::timestamptz, now()) <= COALESCE(NULLIF($1, '')::timestamptz, now() + interval '7 days')) AS starts_before_ends",
            votingEnds,
            effectiveAt,
            votingStarts);
        if (window.empty() || !window[0]["ends_future"].as<bool>() ||
            !window[0]["effective_ok"].as<bool>() ||
            !window[0]["starts_before_ends"].as<bool>())
            throw web::ApiError(422,
                                "INVALID_FIELD",
                                "voting and effective dates are inconsistent");

        auto inserted = transaction.execSqlSync(
            "INSERT INTO monetary_proposals "
            "(organization_id, kind, category, status, title, rationale, "
            " financial_impact, supply_change, purchasing_power_impact, "
            " amount, recipient_wallet_id, proposer_member_id, "
            " voting_starts_at, voting_ends_at, effective_at) "
            "VALUES ($1, $2, $3, 'OPEN', $4, $5, $6, $7, $8, $9, "
            "        NULLIF($10, '')::uuid, $11, "
            "        COALESCE(NULLIF($12, '')::timestamptz, now()), "
            "        COALESCE(NULLIF($13, '')::timestamptz, now() + interval '7 days'), "
            "        COALESCE(NULLIF($14, '')::timestamptz, now())) "
            "RETURNING id::text",
            context.member.organizationId,
            kind,
            category,
            title,
            rationale,
            financialImpact,
            supplyChange,
            purchasingPowerImpact,
            amount,
            recipientWalletId,
            context.member.id,
            votingStarts,
            votingEnds,
            effectiveAt);
        if (inserted.empty())
            throw std::runtime_error("proposal insert failed");
        const std::string proposalId =
            inserted[0]["id"].as<std::string>();

        Json::Value payload;
        payload["kind"] = kind;
        payload["category"] = category;
        payload["amount"] = money(amount);
        payload["recipient_member_id"] =
            recipientMemberId.empty() ? Json::Value::null
                                      : Json::Value(recipientMemberId);
        payload["recipient_wallet_id"] = recipientWalletId.empty()
                                             ? Json::Value::null
                                             : Json::Value(recipientWalletId);
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "PROPOSAL_CREATED",
                                         "monetary_proposal",
                                         proposalId,
                                         payload);
        return loadProposalDetail(transaction, context, proposalId);
    });
}

Json::Value GovernanceService::castVote(const AuthContext& context,
                                        const std::string& proposalId,
                                        const Json::Value& body)
{
    requireDmcMemberWithMfa(context);
    requireUuid(proposalId, "proposal id");

    const std::string voteText = web::requireString(body, "vote", 16);
    parseVoteChoice(voteText);
    const std::string reason = web::optionalString(body, "reason");
    bool conflictDisclosed = false;
    if (body.isMember("conflict_disclosed") &&
        !body["conflict_disclosed"].isNull())
    {
        if (!body["conflict_disclosed"].isBool())
            throw web::ApiError(400,
                                "INVALID_FIELD",
                                "conflict_disclosed must be a boolean");
        conflictDisclosed = body["conflict_disclosed"].asBool();
    }

    return infrastructure::inTransaction([&](Transaction& transaction) {
        const LockedProposal proposal = lockProposal(
            transaction, context.member.organizationId, proposalId);
        if (proposal.status != "OPEN")
            throw web::ApiError(409,
                                "PROPOSAL_NOT_OPEN",
                                "Only open proposals accept votes");
        if (!proposal.votingStarted)
            throw web::ApiError(409,
                                "VOTING_NOT_OPEN",
                                "The notice period has not ended");
        if (proposal.votingClosed)
            throw web::ApiError(409,
                                "VOTING_CLOSED",
                                "The voting period has ended");

        if (!proposal.recipientWalletId.empty())
        {
            auto owner = transaction.execSqlSync(
                "SELECT owner_member_id::text AS owner_member_id FROM wallets "
                "WHERE id = $1 AND organization_id = $2",
                proposal.recipientWalletId,
                context.member.organizationId);
            if (!owner.empty() && !owner[0]["owner_member_id"].isNull() &&
                owner[0]["owner_member_id"].as<std::string>() ==
                    context.member.id &&
                voteText != "RECUSE")
                throw web::ApiError(
                    403,
                    "CONFLICT_RECUSAL_REQUIRED",
                    "A member with a direct financial interest in the proposal "
                    "must recuse");
        }

        auto existing = transaction.execSqlSync(
            "SELECT 1 FROM governance_votes "
            "WHERE proposal_id = $1 AND organization_id = $2 "
            "AND voter_id = $3",
            proposalId,
            context.member.organizationId,
            context.member.id);
        if (!existing.empty())
            throw web::ApiError(409,
                                "ALREADY_VOTED",
                                "This member has already voted on the "
                                "proposal");

        transaction.execSqlSync(
            "INSERT INTO governance_votes "
            "(organization_id, proposal_id, voter_id, vote, reason, "
            " conflict_disclosed) VALUES ($1, $2, $3, $4, $5, $6)",
            context.member.organizationId,
            proposalId,
            context.member.id,
            voteText,
            reason,
            conflictDisclosed);

        Json::Value votePayload;
        votePayload["vote"] = voteText;
        votePayload["conflict_disclosed"] = conflictDisclosed;
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "VOTE_CAST",
                                         "monetary_proposal",
                                         proposalId,
                                         votePayload);

        const ProposalSettings settings =
            loadSettings(transaction, context.member.organizationId);
        const int thresholdBps =
            approvalThresholdBps(proposal.kind, proposal.category, settings);
        const auto voters =
            loadEligibleVoters(transaction, context.member.organizationId);
        const LoadedVotes votes = loadVotes(
            transaction, context.member.organizationId, proposalId);

        domain::VotingRules rules;
        rules.quorumBps = settings.quorumBps;
        rules.approvalBps = thresholdBps;
        rules.requireEvaluatorForQuorum = true;
        rules.requireAllEvaluatorsApproval = false;
        rules.minimumEvaluatorApprovals =
            needsEvaluatorSeats(proposal.category) ? 2 : 0;
        const domain::VotingResult result =
            domain::evaluateVotes(voters, votes.casts, rules);

        if (result.approved)
        {
            const bool executable = proposal.kind == "ISSUANCE" ||
                                    proposal.kind == "RETIREMENT";
            if (executable && !proposal.effectiveReached)
            {
                auto updated = transaction.execSqlSync(
                    "UPDATE monetary_proposals SET status = 'SCHEDULED', "
                    "decided_at = now(), "
                    "decision_note = 'Approved; waiting for the effective date' "
                    "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                    proposalId,
                    context.member.organizationId);
                if (updated.empty())
                    throw std::runtime_error("proposal scheduling failed");
                Json::Value payload;
                payload["approvals"] = result.approvals;
                payload["rejections"] = result.rejections;
                payload["abstentions"] = result.abstentions;
                auditProposalEvent(transaction,
                                   context,
                                   "PROPOSAL_SCHEDULED",
                                   proposal,
                                   payload);
            }
            else
            {
                executeApprovedProposal(transaction, context, proposal);
            }
        }
        else if (result.rejected)
        {
            auto updated = transaction.execSqlSync(
                "UPDATE monetary_proposals "
                "SET status = 'REJECTED', decided_at = now(), "
                "decision_note = 'Rejected by the recorded vote' "
                "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
                proposalId,
                context.member.organizationId);
            if (updated.empty())
                throw std::runtime_error("proposal rejection update failed");

            Json::Value payload;
            payload["approvals"] = result.approvals;
            payload["rejections"] = result.rejections;
            payload["abstentions"] = result.abstentions;
            payload["approval_ratio_bps"] = result.approvalRatioBps;
            auditProposalEvent(transaction,
                               context,
                               "PROPOSAL_REJECTED",
                               proposal,
                               payload);
        }

        return loadProposalDetail(transaction, context, proposalId);
    });
}

Json::Value GovernanceService::cancelProposal(const AuthContext& context,
                                              const std::string& proposalId,
                                              const Json::Value& body)
{
    requireUuid(proposalId, "proposal id");
    const std::string reason = web::optionalString(body, "reason");

    return infrastructure::inTransaction([&](Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT id::text AS id, kind, category, status, title, amount, "
            "recipient_wallet_id::text AS recipient_wallet_id, "
            "proposer_member_id::text AS proposer_member_id "
            "FROM monetary_proposals "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            proposalId,
            context.member.organizationId);
        if (rows.empty())
            throw web::ApiError(
                404, "PROPOSAL_NOT_FOUND", "Proposal not found");

        const std::string status = rows[0]["status"].as<std::string>();
        if (status != "OPEN" && status != "SCHEDULED")
            throw web::ApiError(409,
                                "PROPOSAL_NOT_CANCELLABLE",
                                "Only open or scheduled proposals can be cancelled");
        const std::string proposerId =
            rows[0]["proposer_member_id"].as<std::string>();
        if (proposerId != context.member.id &&
            !context.member.hasRole("ADMIN"))
            throw web::ApiError(403,
                                "FORBIDDEN",
                                "Only the proposer or an administrator may "
                                "cancel this proposal");

        auto updated = transaction.execSqlSync(
            "UPDATE monetary_proposals "
            "SET status = 'CANCELLED', decided_at = now() "
            "WHERE id = $1 AND organization_id = $2 RETURNING id::text",
            proposalId,
            context.member.organizationId);
        if (updated.empty())
            throw std::runtime_error("proposal cancellation update failed");

        LockedProposal proposal;
        proposal.id = proposalId;
        proposal.kind = rows[0]["kind"].as<std::string>();
        proposal.category = rows[0]["category"].as<std::string>();
        proposal.status = "CANCELLED";
        proposal.title = rows[0]["title"].as<std::string>();
        proposal.recipientWalletId =
            rows[0]["recipient_wallet_id"].as<std::string>();
        proposal.amount = rows[0]["amount"].as<std::int64_t>();

        Json::Value payload;
        if (!reason.empty())
            payload["reason"] = reason;
        auditProposalEvent(transaction,
                           context,
                           "PROPOSAL_CANCELLED",
                           proposal,
                           payload);
        return loadProposalDetail(transaction, context, proposalId);
    });
}

Json::Value GovernanceService::thresholds(const AuthContext& context)
{
    auto settings = Database::client().execSqlSync(
        "SELECT quorum_bps, issuance_threshold_bps, "
        "extraordinary_threshold_bps, retirement_threshold_bps "
        "FROM organization_settings WHERE organization_id = $1",
        context.member.organizationId);
    if (settings.empty())
        throw std::runtime_error("organization settings not found");

    auto counts = Database::client().execSqlSync(
        "SELECT COUNT(*) AS dmc_member_count, "
        "SUM(CASE WHEN EXISTS ("
        "  SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
        "  AND r.role_code = 'EVALUATOR') THEN 1 ELSE 0 END) AS evaluator_count "
        "FROM members m "
        "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' "
        "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id "
        "            AND r.role_code = 'DMC_MEMBER')",
        context.member.organizationId);
    if (counts.empty())
        throw std::runtime_error("member counts unavailable");

    Json::Value result;
    result["quorum_bps"] = settings[0]["quorum_bps"].as<int>();
    result["issuance_threshold_bps"] =
        settings[0]["issuance_threshold_bps"].as<int>();
    result["extraordinary_threshold_bps"] =
        settings[0]["extraordinary_threshold_bps"].as<int>();
    result["retirement_threshold_bps"] =
        settings[0]["retirement_threshold_bps"].as<int>();
    result["dmc_member_count"] =
        counts[0]["dmc_member_count"].as<int>();
    result["evaluator_count"] =
        counts[0]["evaluator_count"].as<int>();
    return result;
}

int GovernanceService::settleDueProposals()
{
    auto due = infrastructure::Database::client().execSqlSync(
        "SELECT id::text AS id, organization_id::text AS organization_id, status "
        "FROM monetary_proposals "
        "WHERE (status = 'OPEN' AND voting_ends_at <= now()) "
        "   OR (status = 'SCHEDULED' AND effective_at <= now()) "
        "ORDER BY voting_ends_at LIMIT 50");
    int processed = 0;
    for (const auto& row : due)
    {
        const std::string proposalId = row["id"].as<std::string>();
        const std::string organizationId =
            row["organization_id"].as<std::string>();
        try
        {
            infrastructure::inTransaction([&](Transaction& transaction) {
                const LockedProposal proposal =
                    lockProposal(transaction, organizationId, proposalId);

                AuthContext actor;
                actor.member.id = proposal.proposerMemberId;
                actor.member.organizationId = organizationId;
                auto treasury = transaction.execSqlSync(
                    "SELECT id::text AS id FROM members "
                    "WHERE organization_id = $1 AND username = '__treasury__'",
                    organizationId);
                if (!treasury.empty())
                    actor.member.id = treasury[0]["id"].as<std::string>();

                if (proposal.status == "OPEN")
                {
                    if (!proposal.votingClosed)
                        return;
                    const ProposalSettings settings =
                        loadSettings(transaction, organizationId);
                    const int thresholdBps = approvalThresholdBps(
                        proposal.kind, proposal.category, settings);
                    const auto voters =
                        loadEligibleVoters(transaction, organizationId);
                    const LoadedVotes votes =
                        loadVotes(transaction, organizationId, proposalId);

                    domain::VotingRules rules;
                    rules.quorumBps = settings.quorumBps;
                    rules.approvalBps = thresholdBps;
                    rules.requireEvaluatorForQuorum = true;
                    rules.requireAllEvaluatorsApproval = false;
                    rules.minimumEvaluatorApprovals =
                        needsEvaluatorSeats(proposal.category) ? 2 : 0;
                    const domain::VotingResult result =
                        domain::evaluateVotes(voters, votes.casts, rules);

                    if (result.approved)
                    {
                        const bool executable =
                            proposal.kind == "ISSUANCE" ||
                            proposal.kind == "RETIREMENT";
                        if (executable && !proposal.effectiveReached)
                        {
                            auto updated = transaction.execSqlSync(
                                "UPDATE monetary_proposals "
                                "SET status = 'SCHEDULED', decided_at = now(), "
                                "decision_note = 'Approved; waiting for the effective date' "
                                "WHERE id = $1 AND organization_id = $2 "
                                "RETURNING id::text",
                                proposalId,
                                organizationId);
                            if (updated.empty())
                                throw std::runtime_error(
                                    "proposal scheduling failed");
                            Json::Value payload;
                            payload["approvals"] = result.approvals;
                            payload["rejections"] = result.rejections;
                            payload["abstentions"] = result.abstentions;
                            auditProposalEvent(transaction,
                                               actor,
                                               "PROPOSAL_SCHEDULED",
                                               proposal,
                                               payload);
                        }
                        else
                        {
                            executeApprovedProposal(
                                transaction, actor, proposal);
                        }
                    }
                    else
                    {
                        auto updated = transaction.execSqlSync(
                            "UPDATE monetary_proposals "
                            "SET status = 'REJECTED', decided_at = now(), "
                            "decision_note = 'Voting period ended without approval' "
                            "WHERE id = $1 AND organization_id = $2 "
                            "RETURNING id::text",
                            proposalId,
                            organizationId);
                        if (updated.empty())
                            throw std::runtime_error(
                                "proposal expiry update failed");
                        Json::Value payload;
                        payload["approvals"] = result.approvals;
                        payload["rejections"] = result.rejections;
                        payload["abstentions"] = result.abstentions;
                        payload["approval_ratio_bps"] =
                            result.approvalRatioBps;
                        auditProposalEvent(transaction,
                                           actor,
                                           "PROPOSAL_EXPIRED",
                                           proposal,
                                           payload);
                    }
                }
                else if (proposal.status == "SCHEDULED")
                {
                    if (!proposal.effectiveReached)
                        return;
                    executeApprovedProposal(transaction, actor, proposal);
                }
            });
            ++processed;
        }
        catch (const std::exception&)
        {
            // The next worker tick retries; a failed execution rolls back.
        }
    }
    return processed;
}

}  // namespace dcms::application
