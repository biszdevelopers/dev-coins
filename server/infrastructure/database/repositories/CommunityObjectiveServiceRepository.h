#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class CommunityObjectiveServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectCommunityObjectiveRewards(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM community_objective_rewards " "WHERE objective_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCommunityObjectiveRewards(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO community_objective_rewards " "(organization_id, objective_id, member_id, xp_event_id) " "VALUES ($1, $2, $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCommunityObjectives(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE community_objectives SET status = 'COMPLETED', " "completed_count = $2, completed_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query4(const Db& db, Args&&... args)
    {
        static const std::string sql =  objectiveSelect() + "WHERE o.organization_id = $1 " "ORDER BY o.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT ($1::timestamptz > now()) AS future, " "($2 = '' OR $1::timestamptz > $2::timestamptz) AS ordered";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCommunityObjectives(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO community_objectives " "(organization_id, code, title, description, source_type, " " source_filter, threshold, reward_xp, starts_at, ends_at, " " created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, " " COALESCE(NULLIF($9, '')::timestamptz, now()), " " NULLIF($10, '')::timestamptz, $11) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCommunityObjectives2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE community_objectives SET status = 'CANCELLED' " "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT $1::timestamptz <= now() AS expired";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCommunityObjectives3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE community_objectives SET status = 'EXPIRED' " "WHERE id = $1 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCommunityObjectives4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE community_objectives SET status = 'EXPIRED' " "WHERE status = 'ACTIVE' AND ends_at IS NOT NULL AND ends_at <= now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCommunityObjectives(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, " "created_by::text AS created_by FROM community_objectives " "WHERE status = 'ACTIVE' AND (ends_at IS NULL OR ends_at > now()) " "ORDER BY starts_at LIMIT 20";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectObjective(const Db& db,
                                               bool lock,
                                               Args&&... args)
    {
        const std::string sql =
            objectiveSelect() +
            "WHERE o.id = $1 AND o.organization_id = $2" +
            (lock ? " FOR UPDATE OF o" : "");
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProgress(
        const Db& db, const std::string& sourceType, Args&&... args)
    {
        return db.execSqlSync(progressSql(sourceType),
                              std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectContributors(
        const Db& db, const std::string& sourceType, Args&&... args)
    {
        return db.execSqlSync(contributorSql(sourceType),
                              std::forward<Args>(args)...);
    }

  private:
    static std::string progressSql(const std::string& sourceType)
    {
        if (sourceType == "BOUNTY_ACCEPTED")
            return "SELECT COUNT(*) AS total, "
                   "COUNT(DISTINCT rg.member_id) AS contributors, "
                   "SUM(CASE WHEN rg.member_id = $4 THEN 1 ELSE 0 END) AS own "
                   "FROM reward_grants rg "
                   "JOIN bounties b ON b.id = rg.bounty_id "
                   "WHERE rg.organization_id = $1 "
                   "AND rg.created_at >= $2::timestamptz "
                   "AND (NULLIF($3, '') IS NULL OR "
                   "     rg.created_at < NULLIF($3, '')::timestamptz) "
                   "AND ($5 = '' OR b.category = $5)";
        if (sourceType == "ATLAS_CHALLENGE")
            return "SELECT COUNT(*) AS total, "
                   "COUNT(DISTINCT s.member_id) AS contributors, "
                   "SUM(CASE WHEN s.member_id = $4 THEN 1 ELSE 0 END) AS own "
                   "FROM atlas_challenge_submissions s "
                   "JOIN atlas_challenges c ON c.code = s.challenge_code "
                   "WHERE s.organization_id = $1 AND s.status = 'ACCEPTED' "
                   "AND COALESCE(s.decided_at, s.created_at) >= $2::timestamptz "
                   "AND (NULLIF($3, '') IS NULL OR "
                   "     COALESCE(s.decided_at, s.created_at) < "
                   "         NULLIF($3, '')::timestamptz) "
                   "AND ($5 = '' OR c.kind = $5)";
        return "SELECT COUNT(*) AS total, "
               "COUNT(DISTINCT p.member_id) AS contributors, "
               "SUM(CASE WHEN p.member_id = $4 THEN 1 ELSE 0 END) AS own "
               "FROM game_session_players p "
               "JOIN game_sessions gs ON gs.id = p.session_id "
               "WHERE gs.organization_id = $1 AND gs.status = 'COMPLETED' "
               "AND gs.mode <> 'SANDBOX' "
               "AND COALESCE(gs.completed_at, gs.created_at) >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     COALESCE(gs.completed_at, gs.created_at) < "
               "         NULLIF($3, '')::timestamptz) "
               "AND ($5 = '' OR gs.mode = $5)";
    }

    static std::string contributorSql(const std::string& sourceType)
    {
        if (sourceType == "BOUNTY_ACCEPTED")
            return "SELECT DISTINCT rg.member_id::text AS member_id "
                   "FROM reward_grants rg "
                   "JOIN bounties b ON b.id = rg.bounty_id "
                   "WHERE rg.organization_id = $1 "
                   "AND rg.created_at >= $2::timestamptz "
                   "AND (NULLIF($3, '') IS NULL OR "
                   "     rg.created_at < NULLIF($3, '')::timestamptz) "
                   "AND ($4 = '' OR b.category = $4)";
        if (sourceType == "ATLAS_CHALLENGE")
            return "SELECT DISTINCT s.member_id::text AS member_id "
                   "FROM atlas_challenge_submissions s "
                   "JOIN atlas_challenges c ON c.code = s.challenge_code "
                   "WHERE s.organization_id = $1 AND s.status = 'ACCEPTED' "
                   "AND COALESCE(s.decided_at, s.created_at) >= $2::timestamptz "
                   "AND (NULLIF($3, '') IS NULL OR "
                   "     COALESCE(s.decided_at, s.created_at) < "
                   "         NULLIF($3, '')::timestamptz) "
                   "AND ($4 = '' OR c.kind = $4)";
        return "SELECT DISTINCT p.member_id::text AS member_id "
               "FROM game_session_players p "
               "JOIN game_sessions gs ON gs.id = p.session_id "
               "WHERE gs.organization_id = $1 AND gs.status = 'COMPLETED' "
               "AND gs.mode <> 'SANDBOX' "
               "AND COALESCE(gs.completed_at, gs.created_at) >= $2::timestamptz "
               "AND (NULLIF($3, '') IS NULL OR "
               "     COALESCE(gs.completed_at, gs.created_at) < "
               "         NULLIF($3, '')::timestamptz) "
               "AND ($4 = '' OR gs.mode = $4)";
    }

    static std::string objectiveSelect()
    {
        return "SELECT o.id::text AS id, o.organization_id::text AS organization_id, "
               "o.code, o.title, o.description, o.source_type, o.source_filter, "
               "o.threshold, o.reward_xp, o.starts_at::text AS starts_at, "
               "o.ends_at::text AS ends_at, o.status, o.completed_count, "
               "o.completed_at::text AS completed_at, o.created_at::text AS created_at, "
               "creator.username AS created_by, "
               "(SELECT COUNT(*) FROM community_objective_rewards r "
               " WHERE r.objective_id = o.id) AS rewarded_count "
               "FROM community_objectives o "
               "JOIN members creator ON creator.id = o.created_by ";
    }

};

}  // namespace dcms::infrastructure::repositories
