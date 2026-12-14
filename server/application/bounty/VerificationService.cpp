#include "application/bounty/VerificationService.h"

#include <drogon/orm/DbClient.h>

#include <regex>
#include <string>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value verificationJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["submission_id"] = row["submission_id"].as<std::string>();
    item["manual_test_record"] = row["manual_test_record"].as<std::string>();
    item["acceptance_checklist"] =
        row["acceptance_checklist"].as<std::string>();
    item["report_evidence_id"] = nullable(row, "report_evidence_id");
    item["source_inspection"] = row["source_inspection"].as<std::string>();
    item["benchmark_evidence"] = row["benchmark_evidence"].as<std::string>();
    item["reproducibility_record"] =
        row["reproducibility_record"].as<std::string>();
    item["isolated_execution"] = row["isolated_execution"].as<std::string>();
    item["recorded_by"] = row["recorded_by"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["updated_at"] = row["updated_at"].as<std::string>();
    return item;
}

std::string selectSql()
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

drogon::orm::Row loadSubmission(infrastructure::Transaction& transaction,
                                const std::string& organizationId,
                                const std::string& submissionId)
{
    auto rows = transaction.execSqlSync(
        "SELECT s.id::text AS id, s.member_id::text AS member_id, "
        "b.reviewer_id::text AS reviewer_id "
        "FROM submissions s JOIN bounties b ON b.id = s.bounty_id "
        "WHERE s.id = $1 AND s.organization_id = $2",
        submissionId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "SUBMISSION_NOT_FOUND", "Submission not found");
    return rows[0];
}

}  // namespace

Json::Value VerificationService::get(const AuthContext& context,
                                     const std::string& submissionId)
{
    if (!std::regex_match(submissionId, kIdPattern))
        throw web::ApiError(404, "SUBMISSION_NOT_FOUND", "Submission not found");
    auto rows = infrastructure::Database::client().execSqlSync(
        selectSql() + "WHERE v.organization_id = $1 AND v.submission_id = $2",
        context.member.organizationId,
        submissionId);
    if (rows.empty())
        return Json::Value::null;
    return verificationJson(rows[0]);
}

Json::Value VerificationService::save(const AuthContext& context,
                                      const std::string& submissionId,
                                      const Json::Value& body)
{
    if (!std::regex_match(submissionId, kIdPattern))
        throw web::ApiError(404, "SUBMISSION_NOT_FOUND", "Submission not found");
    const std::string manual = web::optionalString(body, "manual_test_record");
    const std::string checklist =
        web::optionalString(body, "acceptance_checklist");
    const std::string source = web::optionalString(body, "source_inspection");
    const std::string benchmark =
        web::optionalString(body, "benchmark_evidence");
    const std::string reproducibility =
        web::optionalString(body, "reproducibility_record");
    const std::string isolated =
        web::optionalString(body, "isolated_execution");
    const std::string evidenceId =
        web::optionalString(body, "report_evidence_id");
    if (!evidenceId.empty() && !std::regex_match(evidenceId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid report evidence id");
    for (const auto* value : {&manual, &checklist, &source, &benchmark,
                              &reproducibility, &isolated})
        if (value->size() > 20000)
            throw web::ApiError(400, "INVALID_FIELD",
                                "verification fields are limited to 20000 characters");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto submission =
                loadSubmission(transaction,
                               context.member.organizationId,
                               submissionId);
            if (!context.member.hasRole("ADMIN") &&
                context.member.id !=
                    submission["reviewer_id"].as<std::string>())
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the assigned reviewer may record verification");
            if (!evidenceId.empty())
            {
                auto evidence = transaction.execSqlSync(
                    "SELECT 1 FROM evidence_items WHERE id = $1 "
                    "AND organization_id = $2 AND status <> 'DELETED'",
                    evidenceId,
                    context.member.organizationId);
                if (evidence.empty())
                    throw web::ApiError(404, "EVIDENCE_NOT_FOUND",
                                        "Evidence not found");
            }
            auto rows = transaction.execSqlSync(
                "INSERT INTO submission_verifications "
                "(organization_id, submission_id, manual_test_record, "
                " acceptance_checklist, report_evidence_id, source_inspection, "
                " benchmark_evidence, reproducibility_record, isolated_execution, "
                " recorded_by) "
                "VALUES ($1, $2, $3, $4, NULLIF($5, '')::uuid, $6, $7, $8, $9, $10) "
                "ON CONFLICT (submission_id) DO UPDATE SET "
                "manual_test_record = EXCLUDED.manual_test_record, "
                "acceptance_checklist = EXCLUDED.acceptance_checklist, "
                "report_evidence_id = EXCLUDED.report_evidence_id, "
                "source_inspection = EXCLUDED.source_inspection, "
                "benchmark_evidence = EXCLUDED.benchmark_evidence, "
                "reproducibility_record = EXCLUDED.reproducibility_record, "
                "isolated_execution = EXCLUDED.isolated_execution, "
                "recorded_by = EXCLUDED.recorded_by, updated_at = now() "
                "RETURNING id::text AS id",
                context.member.organizationId,
                submissionId,
                manual,
                checklist,
                evidenceId,
                source,
                benchmark,
                reproducibility,
                isolated,
                context.member.id);
            Json::Value payload;
            payload["verification_id"] = rows[0]["id"].as<std::string>();
            payload["submission_id"] = submissionId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SUBMISSION_VERIFICATION_RECORDED",
                                             "submission_verification",
                                             rows[0]["id"].as<std::string>(),
                                             payload);
            auto updated = transaction.execSqlSync(
                selectSql() + "WHERE v.id = $1", rows[0]["id"].as<std::string>());
            return verificationJson(updated[0]);
        });
}

}  // namespace dcms::application
