#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class VerificationServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.member_id::text AS member_id, " "b.claimed_by::text AS claimant_id, b.reviewer_id::text AS reviewer_id " "FROM submissions s JOIN bounties b ON b.id = s.bounty_id " "WHERE s.id = $1 AND s.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query2(const Db& db, Args&&... args)
    {
        static const std::string sql =  selectSql() + "WHERE v.organization_id = $1 AND v.submission_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM evidence_items WHERE id = $1 " "AND organization_id = $2 AND status <> 'DELETED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertSubmissionVerifications(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO submission_verifications " "(organization_id, submission_id, manual_test_record, " " acceptance_checklist, report_evidence_id, source_inspection, " " benchmark_evidence, reproducibility_record, isolated_execution, " " recorded_by) " "VALUES ($1, $2, $3, $4, NULLIF($5, '')::uuid, $6, $7, $8, $9, $10) " "ON CONFLICT (submission_id) DO UPDATE SET " "manual_test_record = EXCLUDED.manual_test_record, " "acceptance_checklist = EXCLUDED.acceptance_checklist, " "report_evidence_id = EXCLUDED.report_evidence_id, " "source_inspection = EXCLUDED.source_inspection, " "benchmark_evidence = EXCLUDED.benchmark_evidence, " "reproducibility_record = EXCLUDED.reproducibility_record, " "isolated_execution = EXCLUDED.isolated_execution, " "recorded_by = EXCLUDED.recorded_by, updated_at = now() " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query5(const Db& db, Args&&... args)
    {
        static const std::string sql =  selectSql() + "WHERE v.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string selectSql()
    {
        return "SELECT v.id::text AS id, v.submission_id::text AS submission_id, "
               "v.manual_test_record, v.acceptance_checklist, "
               "v.report_evidence_id::text AS report_evidence_id, "
               "v.source_inspection, v.benchmark_evidence, "
               "v.reproducibility_record, v.isolated_execution, "
               "m.username AS recorded_by, v.created_at::text AS created_at, "
               "v.updated_at::text AS updated_at "
               "FROM submission_verifications v "
               "JOIN members m ON m.id = v.recorded_by ";
    }

};

}  // namespace dcms::infrastructure::repositories
