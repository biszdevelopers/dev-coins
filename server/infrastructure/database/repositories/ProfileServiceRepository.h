#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ProfileServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, m.username, m.display_name, m.biography, " "m.profile_visibility, m.show_contributions, m.show_collection, " "m.show_achievements, m.avatar_evidence_id::text AS avatar_evidence_id, " "e.filename AS avatar_filename, m.favorite_card_code, " "f.name AS favorite_card_name, " "m.selected_mastery_tracks AS selected_mastery_tracks, " "COALESCE(v.total, 0) AS verified, m.created_at::text AS created_at " "FROM members m " "LEFT JOIN evidence_items e ON e.id = m.avatar_evidence_id " "LEFT JOIN card_definitions f ON f.code = m.favorite_card_code " "LEFT JOIN verified_experience v " " ON v.organization_id = m.organization_id AND v.member_id = m.id " "WHERE m.id = $1 AND m.organization_id = $2 AND m.status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMasteryTracks(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.code, t.name, t.description, t.sort_order, " " m.stage, ms.name AS stage_name, " " ms.criteria AS stage_criteria, " " m.awarded_at::text AS awarded_at " "FROM mastery_tracks t " "LEFT JOIN member_mastery m ON m.track_code = t.code " " AND m.organization_id = $1 AND m.member_id = $2 " "LEFT JOIN mastery_stages ms ON ms.track_code = t.code " " AND ms.stage = m.stage " "ORDER BY t.sort_order";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS grants, COALESCE(SUM(amount), 0) AS amount " "FROM reward_grants WHERE organization_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT b.title, b.category, rg.amount, rg.created_at::text AS created_at " "FROM reward_grants rg JOIN bounties b ON b.id = rg.bounty_id " "WHERE rg.organization_id = $1 AND rg.member_id = $2 " "ORDER BY rg.created_at DESC LIMIT 10";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(DISTINCT definition_id) AS distinct_cards " "FROM card_instances WHERE organization_id = $1 " "AND owner_member_id = $2 AND destroyed_at IS NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT d.code, d.name, c.name AS collection, d.rarity " "FROM card_instances i JOIN card_definitions d ON d.id = i.definition_id " "JOIN archive_collections c ON c.id = d.collection_id " "WHERE i.organization_id = $1 AND i.owner_member_id = $2 " "AND i.destroyed_at IS NULL " "ORDER BY i.acquired_at DESC LIMIT 5";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberAchievements(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.code, a.name, a.description, ma.awarded_at::text AS awarded_at " "FROM member_achievements ma JOIN achievements a ON a.code = ma.code " "WHERE ma.organization_id = $1 AND ma.member_id = $2 " "ORDER BY ma.awarded_at DESC LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT biography, avatar_evidence_id::text AS avatar_id, " "favorite_card_code, profile_visibility, show_contributions, " "show_collection, show_achievements, " "selected_mastery_tracks AS tracks " "FROM members WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM evidence_items WHERE id = $1 " "AND organization_id = $2 AND uploader_member_id = $3 " "AND status = 'VERIFIED' AND visibility = 'ORGANIZATION' " "AND content_type LIKE 'image/%'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM card_definitions WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMasteryTracks2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM mastery_tracks WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET biography = $2, avatar_evidence_id = " "NULLIF($3, '')::uuid, favorite_card_code = NULLIF($4, ''), " "profile_visibility = $5, show_contributions = $6, " "show_collection = $7, show_achievements = $8, " "selected_mastery_tracks = $9::jsonb " "WHERE id = $1 AND organization_id = $10";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2) " "AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberMastery(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, m.display_name, " "COALESCE(v.total, 0) AS verified, " "(SELECT COUNT(*) FROM member_mastery mm " " WHERE mm.organization_id = m.organization_id AND mm.member_id = m.id) " "AS mastery_count " "FROM members m " "LEFT JOIN verified_experience v " " ON v.organization_id = m.organization_id AND v.member_id = m.id " "WHERE m.organization_id = $1 AND m.status = 'ACTIVE' " "AND m.profile_visibility = 'MEMBERS' " "ORDER BY verified DESC, m.display_name LIMIT 10";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, is_system FROM members " "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMasteryTracks3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT name FROM mastery_tracks WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberMastery2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT stage FROM member_mastery WHERE organization_id = $1 " "AND member_id = $2 AND track_code = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberMastery(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_mastery " "(organization_id, member_id, track_code, stage, evidence, awarded_by) " "VALUES ($1, $2, $3, $4, $5, $6) " "ON CONFLICT (organization_id, member_id, track_code) DO UPDATE " "SET stage = EXCLUDED.stage, evidence = EXCLUDED.evidence, " "awarded_by = EXCLUDED.awarded_by, awarded_at = now() " "RETURNING awarded_at::text AS awarded_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
