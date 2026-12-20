#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AtlasServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasContentVersions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(MAX(version), 0) + 1 AS next FROM atlas_content_versions " "WHERE content_type = $1 AND code = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasContentVersions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_content_versions " "(content_type, code, version, payload, published, created_by) " "VALUES ($1, $2, $3, $4::jsonb, $5, $6)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasProgress(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.region_code, r.name AS region_name, " " c.title, c.description, c.knowledge_entry, " " c.sort_order, c.prerequisite_code, c.scenario_code, " " c.challenge_code, c.xp_reward, r.sort_order AS region_order, " " r.season_code, r.ends_at::text AS region_ends_at, " " (r.ends_at IS NOT NULL AND r.ends_at <= now()) AS ended, " " (p.completed_at IS NOT NULL) AS completed, " " p.completed_at, p.xp_awarded, " " (c.prerequisite_code IS NULL OR EXISTS (" " SELECT 1 FROM atlas_progress pp " " WHERE pp.organization_id = $1 AND pp.member_id = $2 " " AND pp.chapter_code = c.prerequisite_code)) AS prerequisite_met, " " (c.scenario_code IS NULL OR EXISTS (" " SELECT 1 FROM game_sessions s " " JOIN game_scenarios g ON g.id = s.scenario_id " " WHERE s.organization_id = $1 AND g.code = c.scenario_code " " AND s.status = 'COMPLETED' AND s.mode <> 'SANDBOX' " " AND (s.host_member_id = $2 OR EXISTS (" " SELECT 1 FROM game_session_players gp " " WHERE gp.session_id = s.id AND gp.member_id = $2 " " AND gp.status = 'JOINED')))) AS scenario_met, " " (c.challenge_code IS NULL OR EXISTS (" " SELECT 1 FROM atlas_challenge_submissions a " " WHERE a.organization_id = $1 AND a.member_id = $2 " " AND a.challenge_code = c.challenge_code " " AND a.status = 'ACCEPTED')) AS challenge_met " "FROM atlas_chapters c " "JOIN atlas_regions r ON r.code = c.region_code " "LEFT JOIN atlas_progress p ON p.organization_id = $1 " " AND p.member_id = $2 AND p.chapter_code = c.code " "WHERE c.published AND r.published " "AND (r.starts_at IS NULL OR r.starts_at <= now()) " "ORDER BY r.sort_order, c.sort_order";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.title, c.prerequisite_code, c.scenario_code, " " c.challenge_code, c.xp_reward, c.published, " " r.published AS region_published, " " (r.starts_at IS NOT NULL AND r.starts_at > now()) AS not_started, " " (r.ends_at IS NOT NULL AND r.ends_at <= now()) AS ended " "FROM atlas_chapters c " "JOIN atlas_regions r ON r.code = c.region_code " "WHERE c.code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasProgress2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT completed_at, xp_awarded FROM atlas_progress " "WHERE organization_id = $1 AND member_id = $2 " "AND chapter_code = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasProgress3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_progress " "WHERE organization_id = $1 AND member_id = $2 " "AND chapter_code = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM game_sessions s " "JOIN game_scenarios g ON g.id = s.scenario_id " "WHERE s.organization_id = $1 AND g.code = $2 " "AND s.status = 'COMPLETED' AND s.mode <> 'SANDBOX' " "AND (s.host_member_id = $3 OR EXISTS (" " SELECT 1 FROM game_session_players gp " " WHERE gp.session_id = s.id AND gp.member_id = $3 " " AND gp.status = 'JOINED')) LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallengeSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_challenge_submissions " "WHERE organization_id = $1 AND member_id = $2 " "AND challenge_code = $3 AND status = 'ACCEPTED' LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasProgress(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_progress " "(organization_id, member_id, chapter_code, reward_claimed_at, xp_awarded) " "VALUES ($1, $2, $3, now(), $4) " "ON CONFLICT DO NOTHING RETURNING 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallenges(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.title, c.prompt, c.kind, c.difficulty, c.xp_reward, " " c.evidence_required, c.rubric::text AS rubric, " " s.id::text AS submission_id, s.status, s.score, s.feedback, " " s.created_at AS submitted_at " "FROM atlas_challenges c " "LEFT JOIN (" " SELECT a.*, ROW_NUMBER() OVER (PARTITION BY a.challenge_code " " ORDER BY a.created_at DESC) AS row_number " " FROM atlas_challenge_submissions a " " WHERE a.organization_id = $1 AND a.member_id = $2) s " " ON s.challenge_code = c.code AND s.row_number = 1 " "WHERE c.published " "ORDER BY CASE c.difficulty WHEN 'INTRO' THEN 1 WHEN 'STANDARD' THEN 2 " " WHEN 'ADVANCED' THEN 3 ELSE 4 END, c.title";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallenges2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT code, title, xp_reward FROM atlas_challenges " "WHERE code = $1 AND published FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallengeSubmissions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_challenge_submissions " "WHERE organization_id = $1 AND member_id = $2 " "AND challenge_code = $3 AND status = 'ACCEPTED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasChallengeSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_challenge_submissions " "(organization_id, member_id, challenge_code, content) " "VALUES ($1, $2, $3, $4) RETURNING id::text AS id, created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallengeSubmissions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.id::text AS id, a.challenge_code, c.title AS challenge_title, " " a.member_id::text AS member_id, m.username, a.content, a.status, " " a.score, a.feedback, a.created_at, a.decided_at " "FROM atlas_challenge_submissions a " "JOIN atlas_challenges c ON c.code = a.challenge_code " "JOIN members m ON m.id = a.member_id " "WHERE a.organization_id = $1 AND (NOT $2 OR a.member_id = $3) " "ORDER BY a.created_at DESC LIMIT $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallengeSubmissions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.id::text AS id, a.organization_id::text AS organization_id, " " a.member_id::text AS member_id, a.challenge_code, " " a.status, a.content, a.created_at, a.decided_at, " " a.score, a.feedback, " " c.title AS challenge_title, c.xp_reward, " " m.username " "FROM atlas_challenge_submissions a " "JOIN atlas_challenges c ON c.code = a.challenge_code " "JOIN members m ON m.id = a.member_id " "WHERE a.id = $1 AND a.organization_id = $2 FOR UPDATE OF a";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAtlasChallengeSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE atlas_challenge_submissions SET status = $2, score = $3, " "feedback = $4, reviewer_id = $5, decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.title, c.xp_reward, c.prerequisite_code " "FROM atlas_chapters c " "WHERE c.challenge_code = $1 AND c.published " "AND NOT EXISTS (SELECT 1 FROM atlas_progress p " " WHERE p.organization_id = $2 AND p.member_id = $3 " " AND p.chapter_code = c.code)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasProgress4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_progress " "WHERE organization_id = $1 AND member_id = $2 " "AND chapter_code = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasProgress2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_progress " "(organization_id, member_id, chapter_code, reward_claimed_at, " " xp_awarded) VALUES ($1, $2, $3, now(), $4) " "ON CONFLICT DO NOTHING RETURNING 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT r.code, r.name, r.description, r.sort_order, r.published, " "r.season_code, r.starts_at::text AS starts_at, " "r.ends_at::text AS ends_at, " "r.updated_at::text AS updated_at, " "(SELECT COUNT(*) FROM atlas_chapters c WHERE c.region_code = r.code) " "AS chapter_count, " "(SELECT COUNT(*) FROM atlas_content_versions v " " WHERE v.content_type = 'REGION' AND v.code = r.code) AS version_count " "FROM atlas_regions r ORDER BY r.sort_order, r.code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasContentVersions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.region_code, c.title, c.description, c.knowledge_entry, " "c.sort_order, c.prerequisite_code, c.scenario_code, c.challenge_code, " "c.xp_reward, c.published, c.updated_at::text AS updated_at, " "(SELECT COUNT(*) FROM atlas_content_versions v " " WHERE v.content_type = 'CHAPTER' AND v.code = c.code) AS version_count " "FROM atlas_chapters c ORDER BY c.region_code, c.sort_order, c.code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasContentVersions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.title, c.prompt, c.kind, c.difficulty, c.xp_reward, " "c.evidence_required, c.rubric::text AS rubric, c.published, " "c.updated_at::text AS updated_at, " "(SELECT COUNT(*) FROM atlas_content_versions v " " WHERE v.content_type = 'CHALLENGE' AND v.code = c.code) AS version_count " "FROM atlas_challenges c ORDER BY c.difficulty, c.code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasRegions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_regions WHERE code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasRegions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_regions " "(code, name, description, sort_order, published, created_by, " " season_code, starts_at, ends_at) " "VALUES ($1, $2, $3, $4, false, $5, $6, " " NULLIF($7, '')::timestamptz, " " NULLIF($8, '')::timestamptz)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAtlasRegions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE atlas_regions SET name = $2, description = $3, " "sort_order = $4, published = false, season_code = $5, " "starts_at = NULLIF($6, '')::timestamptz, " "ends_at = NULLIF($7, '')::timestamptz, updated_at = now() " "WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasChallenges(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_challenges " "(code, title, prompt, kind, difficulty, xp_reward, " " evidence_required, rubric, published, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8::jsonb, false, $9) " "ON CONFLICT (code) DO UPDATE SET title = EXCLUDED.title, " "prompt = EXCLUDED.prompt, kind = EXCLUDED.kind, " "difficulty = EXCLUDED.difficulty, xp_reward = EXCLUDED.xp_reward, " "evidence_required = EXCLUDED.evidence_required, " "rubric = EXCLUDED.rubric, published = false, updated_at = now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasRegions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_regions WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_chapters WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT prerequisite_code FROM atlas_chapters WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallenges3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM atlas_challenges WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM game_scenarios WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAtlasChapters(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO atlas_chapters " "(code, region_code, title, description, knowledge_entry, sort_order, " " prerequisite_code, scenario_code, challenge_code, xp_reward, " " published, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, ''), NULLIF($8, ''), " " NULLIF($9, ''), $10, false, $11) " "ON CONFLICT (code) DO UPDATE SET region_code = EXCLUDED.region_code, " "title = EXCLUDED.title, description = EXCLUDED.description, " "knowledge_entry = EXCLUDED.knowledge_entry, " "sort_order = EXCLUDED.sort_order, " "prerequisite_code = EXCLUDED.prerequisite_code, " "scenario_code = EXCLUDED.scenario_code, " "challenge_code = EXCLUDED.challenge_code, " "xp_reward = EXCLUDED.xp_reward, published = false, updated_at = now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAtlasRegions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE atlas_regions SET published = true, updated_at = now() " "WHERE code = $1 RETURNING code, name, description, sort_order";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAtlasChallenges(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE atlas_challenges SET published = true, updated_at = now() " "WHERE code = $1 RETURNING code, title, prompt, kind, difficulty, " "xp_reward, evidence_required, rubric::text AS rubric";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChapters6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.region_code, r.published AS region_published " "FROM atlas_chapters c JOIN atlas_regions r ON r.code = c.region_code " "WHERE c.code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAtlasChapters(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE atlas_chapters SET published = true, updated_at = now() " "WHERE code = $1 RETURNING code, region_code, title, description, " "knowledge_entry, sort_order, prerequisite_code, scenario_code, " "challenge_code, xp_reward";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
