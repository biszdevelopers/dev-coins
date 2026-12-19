#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class BountyServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.member_id::text AS member_id, m.username, " "COALESCE(m.display_name, '') AS display_name, t.is_leader, " "t.share_bps, t.status, " "t.allocation_accepted_at, t.requested_at, t.joined_at " "FROM bounty_team_members t " "JOIN members m ON m.id = t.member_id " " AND m.organization_id = t.organization_id " "WHERE t.organization_id = $1 AND t.bounty_id = $2 " "ORDER BY t.is_leader DESC, t.joined_at NULLS LAST, " " t.requested_at, t.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT username, COALESCE(display_name, '') AS display_name " "FROM members WHERE organization_id = $1 AND id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  bountySelect() + "WHERE b.organization_id = $1 AND b.id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, " "EXISTS (SELECT 1 FROM member_roles r WHERE r.member_id = m.id " " AND r.role_code IN ('BOUNTY_REVIEWER', 'ADMIN')) " " AS can_review " "FROM members m " "WHERE m.organization_id = $1 AND lower(m.username) = lower($2) " "AND m.status = 'ACTIVE' AND m.is_system = false";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, status, amount, envelope_consumed " "FROM monetary_proposals " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "AND status = 'ACTIVE' AND is_leader";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, share_bps, " "allocation_accepted_at " "FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' " "ORDER BY joined_at NULLS LAST, requested_at, id FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM reward_grants " "WHERE organization_id = $1 AND submission_id = $2 " "AND member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMonetaryProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE monetary_proposals " "SET envelope_consumed = envelope_consumed + $3 " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertRewardGrants(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO reward_grants " "(organization_id, bounty_id, submission_id, member_id, " " amount, envelope_id, ledger_transaction_id, approved_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertVerifiedExperienceEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO verified_experience_events " "(organization_id, member_id, delta, source, " " reference_type, reference_id, description) " "VALUES ($1, $2, $3, $4, 'REWARD_GRANT', $5, $6)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectVerifiedExperience(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT total FROM verified_experience " "WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, is_leader, share_bps " "FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' " "ORDER BY joined_at NULLS LAST, requested_at, id FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members SET share_bps = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET share_bps = $2, " " allocation_accepted_at = CASE WHEN share_bps <> $2 " " THEN NULL ELSE allocation_accepted_at END " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query16(const Db& db, Args&&... args)
    {
        static const std::string sql =  bountySelect() + "WHERE b.organization_id = $1 " "AND ($2 = '' OR b.status = $2) " "ORDER BY b.created_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM bounties b " "WHERE b.organization_id = $1 AND ($2 = '' OR b.status = $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery18(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery19(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounties " "(organization_id, title, description, objective, deliverables, " " acceptance_criteria, category, difficulty, reward_min, " " reward_max, deadline, reviewer_id, envelope_id, status, rubric, " " created_by, max_team_size, registration_deadline) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9::bigint, $10::bigint, " " NULLIF($11, '')::timestamptz, NULLIF($12, '')::uuid, " " NULLIF($13, '')::uuid, 'OPEN', $14::jsonb, $15, $16, " " NULLIF($17, '')::timestamptz) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBountyMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounty_milestones " "(organization_id, bounty_id, ordinal, title, deliverables, " " acceptance_criteria, deadline, amount_minor) " "VALUES ($1, $2, $3, $4, $5, $6, " " NULLIF($7, '')::timestamptz, $8)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBounties2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status, reviewer_id::text AS reviewer_id, " " created_by::text AS created_by " "FROM bounties " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountiesClaimedBy(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounties SET claimed_by = $3 " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounties " "SET status = 'CLAIMED', claimed_by = $3, claimed_at = now() " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBountyTeamMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounty_team_members " "(organization_id, bounty_id, member_id, is_leader, share_bps, " " status, allocation_accepted_at, joined_at) " "VALUES ($1, $2, $3, true, 10000, 'ACTIVE', now(), now()) " "ON CONFLICT (bounty_id, member_id) DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBountyTeamMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounty_team_members " "(organization_id, bounty_id, member_id, is_leader, share_bps, " " status, allocation_accepted_at, joined_at) " "VALUES ($1, $2, $3, true, 10000, 'ACTIVE', now(), now()) " "ON CONFLICT (bounty_id, member_id) DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS active_count FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBountyTeamMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounty_team_members " "(organization_id, bounty_id, member_id, status) " "VALUES ($1, $2, $3, 'PENDING')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET status = 'PENDING', is_leader = false, share_bps = 0, " " allocation_accepted_at = NULL, requested_at = now(), " " joined_at = NULL, left_at = NULL " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS active_count FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET status = 'ACTIVE', joined_at = now(), left_at = NULL, " " is_leader = false " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members SET allocation_accepted_at = now() " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers9(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET status = 'LEFT', left_at = now(), is_leader = false, " " share_bps = 0, allocation_accepted_at = NULL " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers10(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, id::text AS id, share_bps " "FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND status = 'ACTIVE' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET share_bps = $2, " " allocation_accepted_at = CASE WHEN share_bps <> $2 " " THEN NULL ELSE allocation_accepted_at END " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members SET allocation_accepted_at = now() " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "AND status = 'ACTIVE' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers11(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, is_leader FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 AND member_id = $3 " "AND status = 'ACTIVE' FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM submissions " "WHERE organization_id = $1 AND bounty_id = $2 LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers12(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, member_id::text AS member_id " "FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 " "AND status = 'ACTIVE' AND id <> $3 " "ORDER BY joined_at NULLS LAST, requested_at, id " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers9(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members SET is_leader = false " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers10(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members SET is_leader = true " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyTeamMembers11(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_team_members " "SET status = 'LEFT', left_at = now(), is_leader = false, " " share_bps = 0, allocation_accepted_at = NULL " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBounties3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status, claimed_by::text AS claimed_by " "FROM bounties " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers13(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM bounty_team_members " "WHERE organization_id = $1 AND bounty_id = $2 " "AND member_id = $3 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM bounty_milestones " "WHERE organization_id = $1 AND bounty_id = $2 AND id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO submissions " "(organization_id, bounty_id, member_id, content, status, " " milestone_id) " "VALUES ($1, $2, $3, $4, 'SUBMITTED', " " NULLIF($5, '')::uuid) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_milestones " "SET status = 'SUBMITTED', submission_id = $3 " "WHERE organization_id = $1 AND id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBounties2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounties SET status = 'SUBMITTED' " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSubmissions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, " "s.member_id::text AS member_id, " "s.milestone_id::text AS milestone_id, " "s.status AS submission_status, " "b.reviewer_id::text AS reviewer_id " "FROM submissions s " "JOIN bounties b ON b.id = s.bounty_id " "WHERE s.id = $1 AND s.organization_id = $2 " "FOR UPDATE OF s";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertReviews(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO reviews " "(organization_id, submission_id, reviewer_id, scores, " " total_score, decision, comments) " "VALUES ($1, $2, $3, $4::jsonb, $5, $6, $7) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyMilestones2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, amount_minor, status " "FROM bounty_milestones " "WHERE organization_id = $1 AND bounty_id = $2 AND id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyMilestones3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(amount_minor), 0) AS settled " "FROM bounty_milestones " "WHERE organization_id = $1 AND bounty_id = $2 " "AND status = 'ACCEPTED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE submissions SET status = 'ACCEPTED' " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBounties3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounties SET status = $3 " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyMilestones2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_milestones " "SET status = 'ACCEPTED', settled_at = now() " "WHERE organization_id = $1 AND id = $2 " "AND status IN ('PENDING', 'SUBMITTED') " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateSubmissions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE submissions SET status = $3 " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBounties4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounties SET status = $3 " "WHERE id = $1 AND organization_id = $2 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyMilestones3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_milestones SET status = 'PENDING' " "WHERE organization_id = $1 AND id = $2 " "AND status = 'SUBMITTED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM reward_grants rg " "WHERE rg.organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM reward_grants rg " "WHERE rg.organization_id = $1 AND rg.member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountySubmissions(const Db& db,
                                                       bool privileged,
                                                       Args&&... args)
    {
        std::string sql =
            "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, "
            "s.milestone_id::text AS milestone_id, "
            "s.member_id::text AS member_id, m.username AS member_username, "
            "s.content, s.status, ";
        sql += infrastructure::sqlUtc("s.created_at");
        sql += " AS created_at FROM submissions s "
               "JOIN members m ON m.id = s.member_id "
               "  AND m.organization_id = s.organization_id "
               "WHERE s.organization_id = $1 AND s.bounty_id = $2 ";
        if (!privileged)
            sql += "AND s.member_id = $3 ";
        sql += "ORDER BY s.created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDetailMilestones(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT id::text AS id, bounty_id::text AS bounty_id, ordinal, "
            "title, deliverables, acceptance_criteria, " +
            infrastructure::sqlUtc("deadline") +
            " AS deadline, amount_minor, status, "
            "submission_id::text AS submission_id, " +
            infrastructure::sqlUtc("settled_at") +
            " AS settled_at FROM bounty_milestones "
            "WHERE organization_id = $1 AND bounty_id = $2 ORDER BY ordinal";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyState(const Db& db,
                                                 bool forUpdate,
                                                 Args&&... args)
    {
        std::string sql =
            "SELECT id::text AS id, status, claimed_by::text AS claimed_by, "
            "reviewer_id::text AS reviewer_id, created_by::text AS created_by, "
            "reward_min, reward_max, envelope_id::text AS envelope_id, "
            "rubric::text AS rubric, max_team_size, ";
        sql += infrastructure::sqlUtc("registration_deadline");
        sql += " AS registration_deadline, "
               "(registration_deadline IS NULL OR registration_deadline > now()) "
               "AS registration_open "
               "FROM bounties WHERE organization_id = $1 AND id = $2";
        if (forUpdate)
            sql += " FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrantRows(const Db& db,
                                                     bool privileged,
                                                     Args&&... args)
    {
        std::string sql =
            "SELECT rg.id::text AS id, rg.bounty_id::text AS bounty_id, "
            "b.title AS bounty_title, "
            "rg.submission_id::text AS submission_id, "
            "rg.member_id::text AS member_id, m.username AS member_username, "
            "rg.amount, rg.envelope_id::text AS envelope_id, "
            "e.title AS envelope_title, "
            "rg.ledger_transaction_id::text AS ledger_transaction_id, "
            "rg.approved_by::text AS approved_by, "
            "a.username AS approved_by_username, ";
        sql += infrastructure::sqlUtc("rg.created_at");
        sql += " AS created_at "
               "FROM reward_grants rg "
               "JOIN bounties b ON b.id = rg.bounty_id "
               "  AND b.organization_id = rg.organization_id "
               "JOIN members m ON m.id = rg.member_id "
               "  AND m.organization_id = rg.organization_id "
               "JOIN monetary_proposals e ON e.id = rg.envelope_id "
               "  AND e.organization_id = rg.organization_id "
               "JOIN members a ON a.id = rg.approved_by "
               "  AND a.organization_id = rg.organization_id "
               "WHERE rg.organization_id = $1 ";
        if (privileged)
            sql += "ORDER BY rg.created_at DESC LIMIT $2::int OFFSET $3::int";
        else
            sql += "AND rg.member_id = $2 "
                   "ORDER BY rg.created_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string bountySelect()
    {
        std::string sql =
            "SELECT b.id::text AS id, b.title, b.description, b.objective, "
            "b.deliverables, b.acceptance_criteria, b.category, b.difficulty, "
            "b.reward_min, b.reward_max, b.max_team_size, ";
        sql += infrastructure::sqlUtc("b.deadline");
        sql += " AS deadline, ";
        sql += infrastructure::sqlUtc("b.registration_deadline");
        sql +=
            " AS registration_deadline, b.reviewer_id::text AS reviewer_id, "
            "reviewer.username AS reviewer_username, "
            "b.envelope_id::text AS envelope_id, b.status, "
            "b.rubric::text AS rubric, b.claimed_by::text AS claimed_by, "
            "claimant.username AS claimed_by_username, ";
        sql += infrastructure::sqlUtc("b.claimed_at");
        sql +=
            " AS claimed_at, b.created_by::text AS created_by, "
            "creator.username AS creator_username, ";
        sql += infrastructure::sqlUtc("b.created_at");
        sql +=
            " AS created_at "
            "FROM bounties b "
            "LEFT JOIN members reviewer ON reviewer.id = b.reviewer_id "
            "  AND reviewer.organization_id = b.organization_id "
            "LEFT JOIN members claimant ON claimant.id = b.claimed_by "
            "  AND claimant.organization_id = b.organization_id "
            "JOIN members creator ON creator.id = b.created_by "
            "  AND creator.organization_id = b.organization_id ";
        return sql;
    }

};

}  // namespace dcms::infrastructure::repositories
