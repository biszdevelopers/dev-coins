#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class GovernanceServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT quorum_bps, issuance_threshold_bps, " "extraordinary_threshold_bps, retirement_threshold_bps " "FROM organization_settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS member_id, " "EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code = 'EVALUATOR') AS is_evaluator " "FROM members m " "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' " "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code = 'DMC_MEMBER') " "ORDER BY m.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, category, status, title, amount, " "recipient_wallet_id::text AS recipient_wallet_id, " "proposer_member_id::text AS proposer_member_id, " "(voting_starts_at <= now()) AS voting_started, " "(voting_ends_at <= now()) AS voting_closed, " "(effective_at <= now()) AS effective_reached " "FROM monetary_proposals " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET status = 'EXECUTED', decided_at = now(), " " executed_transaction_id = $3 " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET status = 'APPROVED', " "decided_at = now() WHERE id = $1 AND organization_id = $2 " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET status = 'APPROVED', " "decided_at = now() WHERE id = $1 AND organization_id = $2 " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query7(const Db& db, Args&&... args)
    {
        static const std::string sql =  proposalSelect() + "WHERE p.organization_id = $1 AND p.id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query8(const Db& db, Args&&... args)
    {
        static const std::string sql =  proposalSelect() + "WHERE p.organization_id = $1 " "AND ($2 = '' OR p.status = $2) " "ORDER BY p.created_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM monetary_proposals p " "WHERE p.organization_id = $1 AND ($2 = '' OR p.status = $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS seats FROM members m " "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' " "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code = 'EVALUATOR')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM monetary_proposals " "WHERE organization_id = $1 AND category = 'GENESIS' " "AND status IN ('OPEN', 'APPROVED', 'EXECUTED') LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS member_id, w.id::text AS wallet_id " "FROM members m " "LEFT JOIN wallets w ON w.organization_id = m.organization_id " " AND w.owner_member_id = m.id AND w.kind = 'MEMBER' " "WHERE m.organization_id = $1 " " AND lower(m.username) = lower($2) " " AND m.status = 'ACTIVE' AND m.is_system = false";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT balance FROM wallets " "WHERE organization_id = $1 AND kind = 'TREASURY' " "AND owner_member_id IS NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery14(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT (COALESCE(NULLIF($1, '')::timestamptz, now() + interval '7 days') > now()) AS ends_future, " " (COALESCE(NULLIF($2, '')::timestamptz, now()) >= COALESCE(NULLIF($3, '')::timestamptz, now())) AS effective_ok, " " (COALESCE(NULLIF($3, '')::timestamptz, now()) <= COALESCE(NULLIF($1, '')::timestamptz, now() + interval '7 days')) AS starts_before_ends";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO monetary_proposals " "(organization_id, kind, category, status, title, rationale, " " financial_impact, supply_change, purchasing_power_impact, " " amount, recipient_wallet_id, proposer_member_id, " " voting_starts_at, voting_ends_at, effective_at) " "VALUES ($1, $2, $3, 'OPEN', $4, $5, $6, $7, $8, $9, " " NULLIF($10, '')::uuid, $11, " " COALESCE(NULLIF($12, '')::timestamptz, now()), " " COALESCE(NULLIF($13, '')::timestamptz, now() + interval '7 days'), " " COALESCE(NULLIF($14, '')::timestamptz, now())) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT owner_member_id::text AS owner_member_id FROM wallets " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGovernanceVotes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM governance_votes " "WHERE proposal_id = $1 AND organization_id = $2 " "AND voter_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGovernanceVotes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO governance_votes " "(organization_id, proposal_id, voter_id, vote, reason, " " conflict_disclosed) VALUES ($1, $2, $3, $4, $5, $6)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET status = 'SCHEDULED', " "decided_at = now(), " "decision_note = 'Approved; waiting for the effective date' " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET status = 'REJECTED', decided_at = now(), " "decision_note = 'Rejected by the recorded vote' " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, category, status, title, amount, " "recipient_wallet_id::text AS recipient_wallet_id, " "proposer_member_id::text AS proposer_member_id " "FROM monetary_proposals " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET status = 'CANCELLED', decided_at = now() " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizationSettings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT quorum_bps, issuance_threshold_bps, " "extraordinary_threshold_bps, retirement_threshold_bps " "FROM organization_settings WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS dmc_member_count, " "SUM(CASE WHEN EXISTS (" " SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code = 'EVALUATOR') THEN 1 ELSE 0 END) AS evaluator_count " "FROM members m " "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' " "AND EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code = 'DMC_MEMBER')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, status " "FROM monetary_proposals " "WHERE (status = 'OPEN' AND voting_ends_at <= now()) " " OR (status = 'SCHEDULED' AND effective_at <= now()) " "ORDER BY voting_ends_at LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND username = '__treasury__'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET status = 'SCHEDULED', decided_at = now(), " "decision_note = 'Approved; waiting for the effective date' " "WHERE id = $1 AND organization_id = $2 " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET status = 'REJECTED', decided_at = now(), " "decision_note = 'Voting period ended without approval' " "WHERE id = $1 AND organization_id = $2 " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectVoteRows(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT v.voter_id::text AS voter_id, m.username AS voter_username, "
            "v.vote, v.reason, v.conflict_disclosed, " +
            infrastructure::sqlUtc("v.created_at") +
            " AS created_at "
            "FROM governance_votes v "
            "JOIN members m ON m.id = v.voter_id "
            "  AND m.organization_id = v.organization_id "
            "WHERE v.organization_id = $1 AND v.proposal_id = $2 "
            "ORDER BY v.created_at ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string proposalSelect()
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
        sql += infrastructure::sqlUtc("p.voting_starts_at");
        sql += " AS voting_starts_at, ";
        sql += infrastructure::sqlUtc("p.voting_ends_at");
        sql += " AS voting_ends_at, ";
        sql += infrastructure::sqlUtc("p.effective_at");
        sql += " AS effective_at, p.decision_note, "
               "(p.voting_starts_at <= now()) AS voting_started, "
               "(p.voting_ends_at > now()) AS voting_open, ";
        sql += infrastructure::sqlUtc("p.created_at");
        sql += " AS created_at, ";
        sql += infrastructure::sqlUtc("p.decided_at");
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

};

}  // namespace dcms::infrastructure::repositories
