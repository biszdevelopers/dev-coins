#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class EvidenceServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(size_bytes), 0) AS total " "FROM evidence_items WHERE organization_id = $1 AND uploader_member_id = $2 " "AND status <> 'DELETED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectBountyTeamMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.member_id::text AS member_id, b.claimed_by::text AS claimed_by, " " EXISTS (SELECT 1 FROM bounty_team_members t " " WHERE t.bounty_id = b.id AND t.member_id = $3 " " AND t.status = 'ACTIVE') AS is_team " "FROM submissions s JOIN bounties b ON b.id = s.bounty_id " "WHERE s.id = $1 AND s.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAiClaims(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, reviewer_member_id::text AS reviewer_id " "FROM ai_claims WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id FROM complaints " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAtlasChallengeSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id FROM atlas_challenge_submissions " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM assets WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(size_bytes), 0) AS total FROM evidence_items " "WHERE organization_id = $1 AND status <> 'DELETED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceUploads5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(expected_size), 0) AS total " "FROM evidence_uploads WHERE organization_id = $1 " "AND member_id = $2 AND status = 'UPLOADING' AND expires_at > now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceUploads6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(expected_size), 0) AS total " "FROM evidence_uploads WHERE organization_id = $1 " "AND status = 'UPLOADING' AND expires_at > now()";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows lockOrganization(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM organizations WHERE id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows lockMember(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM members WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertEvidenceUploads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO evidence_uploads " "(organization_id, member_id, filename, content_type, category, " " visibility, association_type, association_id, expected_size, " " chunk_size, total_chunks) " "VALUES ($1, $2, $3, $4, $5, $6, $7, NULLIF($8, '')::uuid, " " $9::bigint, $10::int, $11::int) " "RETURNING id::text AS id, expires_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceUploads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, member_id::text AS member_id, " " expected_size, chunk_size, total_chunks, status, " " (expires_at <= now()) AS is_expired " "FROM evidence_uploads WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceUploads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_uploads SET received_chunks = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceUploads2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, member_id::text AS member_id, filename, " " content_type, category, visibility, association_type, " " association_id::text AS association_id, expected_size, " " chunk_size, total_chunks, status, " " (expires_at <= now()) AS is_expired " "FROM evidence_uploads WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO evidence_items " "(organization_id, uploader_member_id, filename, content_type, " " category, visibility, size_bytes, sha256, storage_key, " " association_type, association_id) " "VALUES ($1, $2, $3, $4, $5, $6, $7::bigint, $8::text, $8::text, $9, " " NULLIF($10, '')::uuid) " "RETURNING id::text AS id, created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceUploads2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_uploads SET status = 'COMPLETED', " "completed_at = now(), received_chunks = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceUploads3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, status FROM evidence_uploads " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceUploads3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_uploads SET status = 'CANCELLED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT e.id::text AS id, e.filename, e.content_type, e.category, " " e.visibility, e.size_bytes, e.sha256, e.association_type, " " e.association_id::text AS association_id, e.status, e.scan_status, " " e.rejection_reason, e.uploader_member_id::text AS uploader_member_id, " " m.username AS uploader_username, e.created_at, e.reviewed_at " "FROM evidence_items e JOIN members m ON m.id = e.uploader_member_id " "WHERE e.organization_id = $1 AND e.status <> 'DELETED' " "AND ($2 = '' OR e.association_type = $2) " "AND ($3 = '' OR e.association_id = NULLIF($3, '')) " "AND (e.uploader_member_id = $4 OR $5::bool OR " " (e.status = 'VERIFIED' AND " " (e.visibility = 'ORGANIZATION' OR " " (e.visibility = 'REVIEWERS' AND $6::bool))) ) " "AND (e.category <> 'AI_EVIDENCE' OR e.uploader_member_id = $4 " " OR $5::bool OR $6::bool) " "ORDER BY e.created_at DESC LIMIT $7::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, uploader_member_id::text AS uploader_member_id, " " filename, content_type, category, visibility, status, sha256 " "FROM evidence_items WHERE id = $1 AND organization_id = $2 " "AND status <> 'DELETED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, uploader_member_id::text AS member_id, " " filename, status FROM evidence_items " "WHERE id = $1 AND organization_id = $2 AND status <> 'DELETED' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET status = $2, rejection_reason = $3, " "reviewer_id = $4, reviewed_at = now(), " "deleted_at = CASE WHEN $2 = 'DELETED' THEN COALESCE(deleted_at, now()) " " ELSE deleted_at END WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM evidence_items " "WHERE id = $1 AND organization_id = $2 AND status <> 'DELETED' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET " "retention_hold = CASE WHEN $2::bool THEN $3::boolean " " ELSE retention_hold END, " "retention_until = CASE WHEN $5::bool THEN " "CASE WHEN NULLIF($4, '') IS NULL " "THEN now() + interval '365 days' " "ELSE NULLIF($4, '')::timestamptz END " "ELSE retention_until END WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT retention_hold, retention_until::text AS retention_until " "FROM evidence_items WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, sha256 FROM evidence_items " "WHERE scan_status = 'NOT_SCANNED' AND status <> 'DELETED' " "ORDER BY created_at LIMIT $1::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET scan_status = 'FAILED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET scan_status = 'PENDING' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET scan_status = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceUploads4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_uploads SET status = 'EXPIRED' " "WHERE status = 'UPLOADING' AND expires_at <= now() " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET avatar_evidence_id = NULL " "WHERE avatar_evidence_id IN (" " SELECT id FROM evidence_items " " WHERE status <> 'DELETED' AND NOT retention_hold " " AND retention_until <= now())";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEvidenceItems6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE evidence_items SET status = 'DELETED', deleted_at = now() " "WHERE status <> 'DELETED' AND NOT retention_hold " "AND retention_until <= now() RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems9(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT sha256 FROM evidence_items " "WHERE status = 'DELETED' AND deleted_at <= now() - interval '30 days' " "AND NOT EXISTS (SELECT 1 FROM evidence_items live " " WHERE live.sha256 = evidence_items.sha256 " " AND live.status <> 'DELETED') " "GROUP BY sha256";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM evidence_items WHERE sha256 = $1 " "AND status = 'DELETED' AND deleted_at <= now() - interval '30 days'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
