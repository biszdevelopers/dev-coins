#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AiSubsidyServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(" " (SELECT (dcpi_usd_cents_per_dc * 10000)::bigint " " FROM index_snapshots s WHERE s.organization_id = $1 " " AND s.stale = false AND s.dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1)," " (SELECT opening_reference_usd_cents_per_dc * 10000 " " FROM organization_settings WHERE organization_id = $1)" ") AS reference";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaims(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.*, model.input_price_micro_per_mtok, " "model.output_price_micro_per_mtok, " "model.cached_input_price_micro_per_mtok, " "model.reasoning_price_micro_per_unit, " "model.tool_price_micro_per_unit, model.discount_bps, " "model.credit_micro, " "comparator.input_price_micro_per_mtok AS c_input, " "comparator.output_price_micro_per_mtok AS c_output, " "comparator.cached_input_price_micro_per_mtok AS c_cached, " "comparator.reasoning_price_micro_per_unit AS c_reasoning, " "comparator.tool_price_micro_per_unit AS c_tool, " "comparator.discount_bps AS c_discount, " "comparator.credit_micro AS c_credit " "FROM ai_claims c JOIN ai_models model ON model.id = c.model_id " "LEFT JOIN ai_models comparator ON comparator.id = c.comparator_model_id " "WHERE c.id = $1 AND c.organization_id = $2 FOR UPDATE OF c";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaims(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claims SET actual_cost_micro = $3, " "comparator_cost_micro = $4, recognized_cost_micro = $5, " "quality_score = $6, subsidy_ceiling_minor = $7, subsidy_minor = $8 " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiModels(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, provider, model_name, model_version, " "billing_period, input_price_micro_per_mtok, " "output_price_micro_per_mtok, cached_input_price_micro_per_mtok, " "reasoning_price_micro_per_unit, tool_price_micro_per_unit, " "discount_bps, credit_micro, official_reference, active, notes, " + infrastructure::sqlUtc("effective_from") + " AS effective_from FROM ai_models ORDER BY provider, model_name, " "model_version";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectReviews(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS submission_id, s.bounty_id::text AS bounty_id, " "b.title, rg.amount AS reward, b.reward_min, b.reward_max, " "(SELECT r.id::text FROM reviews r WHERE r.submission_id = s.id " " AND r.decision = 'ACCEPTED' ORDER BY r.created_at DESC LIMIT 1) " " AS review_id " "FROM submissions s JOIN bounties b ON b.id = s.bounty_id " "JOIN reward_grants rg ON rg.submission_id = s.id " "WHERE s.organization_id = $1 AND s.member_id = $2 " "AND s.status = 'ACCEPTED' ORDER BY s.created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiModels2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, provider, model_name, model_version, " "input_price_micro_per_mtok, output_price_micro_per_mtok " "FROM ai_models WHERE active ORDER BY provider, model_name";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, title, amount, envelope_consumed, " "(amount - envelope_consumed) AS remaining " "FROM monetary_proposals WHERE organization_id = $1 " "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' " "AND amount IS NOT NULL AND amount > envelope_consumed " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAiModels(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO ai_models " "(provider, model_name, model_version, billing_period, " " input_price_micro_per_mtok, output_price_micro_per_mtok, " " cached_input_price_micro_per_mtok, reasoning_price_micro_per_unit, " " tool_price_micro_per_unit, discount_bps, credit_micro, " " official_reference, notes, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14) " "RETURNING id::text AS id, provider, model_name, model_version, " "billing_period, input_price_micro_per_mtok, " "output_price_micro_per_mtok, cached_input_price_micro_per_mtok, " "reasoning_price_micro_per_unit, tool_price_micro_per_unit, " "discount_bps, credit_micro, official_reference, active, notes, " + infrastructure::sqlUtc("effective_from") + " AS effective_from";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.member_id::text AS member_id, " "s.bounty_id::text AS bounty_id, b.reward_max, " "b.reward_min, b.status AS bounty_status, " "(SELECT amount FROM reward_grants rg " " WHERE rg.submission_id = s.id " " AND rg.member_id = s.member_id) AS grant_amount " "FROM submissions s JOIN bounties b ON b.id = s.bounty_id " "WHERE s.id = $1 AND s.organization_id = $2 " "AND s.member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaims2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM ai_claims WHERE organization_id = $1 " "AND submission_id = $2 AND model_id = $3 " "AND period_start = $4::date AND period_end = $5::date " "AND status IN ('SUBMITTED','UNDER_REVIEW','APPROVED','SETTLED')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiModels3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT * FROM ai_models WHERE id = $1 AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiModels4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM ai_models WHERE id = $1 AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAiClaims(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO ai_claims " "(organization_id, member_id, bounty_id, submission_id, " " model_id, comparator_model_id, period_start, period_end, " " input_tokens, output_tokens, cached_input_tokens, " " reasoning_units, tool_units, tool_cost_micro, discount_micro, " " evidence, explanation, functionality, quality, understanding, " " reference_usd_micro_per_dc, base_reward_minor) " "VALUES ($1, $2, $3, $4, $5, NULLIF($6, '')::uuid, " " $7::date, $8::date, $9, $10, $11, $12, $13, $14, $15, " " $16, $17, $18, $19, $20, $21, $22) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiModels5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM ai_models WHERE id = $1 AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaims2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claims SET functionality = $3, quality = $4, " "understanding = $5, comparator_model_id = " "NULLIF($6, '')::uuid, status = 'UNDER_REVIEW', " "reviewer_member_id = $7 WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaims3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claims SET status = 'REJECTED', " "decision_note = $3, reviewer_member_id = $4, " "decided_at = now() WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, amount, envelope_consumed " "FROM monetary_proposals WHERE id = $1 AND organization_id = $2 " "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' " "AND amount IS NOT NULL FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaims3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(subsidy_minor), 0) AS used " "FROM ai_claims WHERE organization_id = $1 AND bounty_id = $2 " "AND id <> $3 AND status IN ('APPROVED', 'SETTLED')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT reward_max FROM bounties WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET envelope_consumed = " "envelope_consumed + $3 WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaims4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claims SET status = 'SETTLED', decision_note = $3, " "reviewer_member_id = $4, envelope_id = $5, " "ledger_transaction_id = $6, xp_event_id = NULLIF($7::bigint, 0), " "decided_at = now() WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaims4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, status FROM ai_claims " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaims5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claims SET status = 'CANCELLED', " "decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaimAppeals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.id::text AS id, a.claim_id::text AS claim_id, " "a.member_id::text AS member_id, m.username, b.title AS bounty_title, " "model.model_name, a.reason, a.evidence, a.status, a.decision_note, " "a.adjustment_minor, a.created_at::text AS created_at, " "a.decided_at::text AS decided_at " "FROM ai_claim_appeals a " "JOIN ai_claims c ON c.id = a.claim_id " "JOIN bounties b ON b.id = c.bounty_id " "JOIN ai_models model ON model.id = c.model_id " "JOIN members m ON m.id = a.member_id " "WHERE a.organization_id = $1 AND (NOT $2::bool OR a.member_id = $3) " "ORDER BY a.created_at DESC LIMIT $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaimAppeals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM ai_claim_appeals WHERE organization_id = $1 " "AND claim_id = $2 AND member_id = $3 AND status = 'OPEN'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAiClaimAppeals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO ai_claim_appeals " "(organization_id, claim_id, member_id, reason, evidence) " "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id, " "created_at::text AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaimAppeals3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.id::text AS id, a.claim_id::text AS claim_id, " "a.member_id::text AS member_id, a.status, " "c.reviewer_member_id::text AS claim_reviewer " "FROM ai_claim_appeals a JOIN ai_claims c ON c.id = a.claim_id " "WHERE a.id = $1 AND a.organization_id = $2 FOR UPDATE OF a";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, amount, envelope_consumed " "FROM monetary_proposals WHERE id = $1 AND organization_id = $2 " "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals SET envelope_consumed = " "envelope_consumed + $2::bigint WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAiClaimAppeals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE ai_claim_appeals SET status = $2, decision_note = $3, " "reviewer_member_id = $4, adjustment_minor = $5::bigint, " "adjustment_transaction_id = NULLIF($6, '')::uuid, " "decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectClaim(const Db& db, bool lock, Args&&... args)
    {
        std::string sql =
            claimSelect() + "WHERE c.id = $1 AND c.organization_id = $2";
        if (lock)
            sql += " FOR UPDATE OF c";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectClaims(const Db& db,
                                            bool privileged,
                                            Args&&... args)
    {
        std::string sql = claimSelect() +
                          "WHERE c.organization_id = $1 "
                          "AND ($2 = '' OR c.status = $2) ";
        if (privileged)
            sql += "ORDER BY c.created_at DESC LIMIT $3::int OFFSET $4::int";
        else
            sql += "AND c.member_id = $3 "
                   "ORDER BY c.created_at DESC LIMIT $4::int OFFSET $5::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string claimSelect()
    {
        return "SELECT c.id::text AS id, c.bounty_id::text AS bounty_id, "
               "b.title AS bounty_title, c.submission_id::text AS submission_id, "
               "c.member_id::text AS member_id, m.username AS member_username, "
               "model.provider, model.model_name, model.model_version, "
               "c.period_start::text AS period_start, "
               "c.period_end::text AS period_end, c.input_tokens, c.output_tokens, "
               "c.cached_input_tokens, c.reasoning_units, c.tool_units, "
               "c.tool_cost_micro, c.discount_micro, c.evidence, c.explanation, "
               "c.functionality, c.quality, c.understanding, "
               "c.comparator_model_id::text AS comparator_model_id, "
               "c.quality_score::text AS quality_score, c.actual_cost_micro, "
               "c.comparator_cost_micro, c.recognized_cost_micro, "
               "c.reference_usd_micro_per_dc, c.base_reward_minor, "
               "c.subsidy_ceiling_minor, c.subsidy_minor, c.status, "
               "c.ledger_transaction_id::text AS ledger_transaction_id, "
               "c.decision_note, reviewer.username AS reviewer_username, " +
               infrastructure::sqlUtc("c.created_at") + " AS created_at, " +
               infrastructure::sqlUtc("c.decided_at") +
               " AS decided_at FROM ai_claims c "
               "JOIN bounties b ON b.id = c.bounty_id "
               "JOIN members m ON m.id = c.member_id "
               "JOIN ai_models model ON model.id = c.model_id "
               "LEFT JOIN members reviewer ON reviewer.id = c.reviewer_member_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
