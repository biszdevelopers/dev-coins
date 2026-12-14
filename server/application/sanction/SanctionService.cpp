#include "application/sanction/SanctionService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

#include "application/notification/NotificationService.h"
#include "application/ledger/LedgerService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");

bool privileged(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("AUDITOR");
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value sanctionJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["reason"] = row["reason"].as<std::string>();
    item["evidence"] = row["evidence"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["proposed_by"] = row["proposed_by_username"].as<std::string>();
    item["approved_by"] = nullable(row, "approved_by_username");
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["penalty_minor"] =
        static_cast<Json::Int64>(row["penalty_minor"].as<std::int64_t>());
    item["penalty_ledger_transaction_id"] =
        nullable(row, "penalty_ledger_transaction_id");
    item["penalty_refund_transaction_id"] =
        nullable(row, "penalty_refund_transaction_id");
    item["appeal_reason"] = row["appeal_reason"].as<std::string>();
    item["appeal_evidence"] = row["appeal_evidence"].as<std::string>();
    item["starts_at"] = nullable(row, "starts_at");
    item["ends_at"] = nullable(row, "ends_at");
    item["appeal_deadline"] = nullable(row, "appeal_deadline");
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = nullable(row, "decided_at");
    return item;
}

std::string sanctionSelect()
{
    return "SELECT s.id::text AS id, s.member_id::text AS member_id, "
           "m.username, s.kind, s.reason, s.evidence, s.status, "
           "proposer.username AS proposed_by_username, "
           "approver.username AS approved_by_username, s.decision_note, "
           "s.penalty_minor, "
           "s.penalty_ledger_transaction_id::text AS penalty_ledger_transaction_id, "
           "s.penalty_refund_transaction_id::text AS penalty_refund_transaction_id, "
           "s.appeal_reason, s.appeal_evidence, "
           "s.starts_at::text AS starts_at, s.ends_at::text AS ends_at, "
           "s.appeal_deadline::text AS appeal_deadline, "
           "s.created_at::text AS created_at, s.decided_at::text AS decided_at "
           "FROM member_sanctions s "
           "JOIN members m ON m.id = s.member_id "
           "JOIN members proposer ON proposer.id = s.proposed_by "
           "LEFT JOIN members approver ON approver.id = s.approved_by ";
}

void reactivateIfClear(infrastructure::Transaction& transaction,
                       const std::string& organizationId,
                       const std::string& memberId)
{
    auto active = transaction.execSqlSync(
        "SELECT 1 FROM member_sanctions WHERE organization_id = $1 "
        "AND member_id = $2 AND kind = 'SUSPENSION' "
        "AND status IN ('ACTIVE','APPEALED') LIMIT 1",
        organizationId,
        memberId);
    if (active.empty())
        transaction.execSqlSync(
            "UPDATE members SET status = 'ACTIVE' WHERE id = $1 "
            "AND organization_id = $2 AND status = 'SUSPENDED'",
            memberId,
            organizationId);
}

}  // namespace

Json::Value SanctionService::list(const AuthContext& context)
{
    const bool admin = privileged(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        sanctionSelect() +
            "WHERE s.organization_id = $1 AND (NOT $2::bool OR "
            "s.member_id = $3) ORDER BY s.created_at DESC LIMIT 100",
        context.member.organizationId,
        !admin,
        context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(sanctionJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = admin;
    return result;
}

Json::Value SanctionService::propose(const AuthContext& context,
                                     const Json::Value& body)
{
    if (!privileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "An evaluator or administrator role is required");
    const std::string memberId = web::requireString(body, "member_id", 36);
    if (!std::regex_match(memberId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid member id");
    const std::string kind = upperCopy(web::requireString(body, "kind", 20));
    if (kind != "WARNING" && kind != "RESTRICTION" && kind != "SUSPENSION")
        throw web::ApiError(400, "INVALID_FIELD", "invalid sanction kind");
    const std::string reason = web::requireString(body, "reason", 5000);
    if (reason.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The reason must be at least 20 characters");
    const std::string evidence = web::optionalString(body, "evidence", "");
    std::int64_t minutes = web::optionalInt64(body, "duration_minutes", 10080);
    minutes = std::max<std::int64_t>(1, std::min<std::int64_t>(minutes, 525600));

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto member = transaction.execSqlSync(
                "SELECT id::text AS id, is_system FROM members "
                "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE'",
                memberId,
                context.member.organizationId);
            if (member.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Active member not found");
            if (member[0]["is_system"].as<bool>())
                throw web::ApiError(422, "SYSTEM_MEMBER",
                                    "System members cannot be sanctioned");
            auto existing = transaction.execSqlSync(
                "SELECT 1 FROM member_sanctions WHERE organization_id = $1 "
                "AND member_id = $2 AND kind = $3 "
                "AND status IN ('PROPOSED','ACTIVE','APPEALED')",
                context.member.organizationId,
                memberId,
                kind);
            if (!existing.empty())
                throw web::ApiError(409, "SANCTION_ALREADY_ACTIVE",
                                    "An active sanction of this kind already exists");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO member_sanctions "
                "(organization_id, member_id, kind, reason, evidence, proposed_by, "
                " proposed_minutes) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                memberId,
                kind,
                reason,
                evidence,
                context.member.id,
                static_cast<int>(minutes));
            if (inserted.empty())
                throw web::ApiError(500, "SANCTION_FAILED",
                                    "Could not record the sanction proposal");
            Json::Value payload;
            payload["sanction_id"] = inserted[0]["id"].as<std::string>();
            payload["member_id"] = memberId;
            payload["kind"] = kind;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SANCTION_PROPOSED",
                                             "sanction",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            auto rows = transaction.execSqlSync(
                sanctionSelect() + "WHERE s.id = $1",
                inserted[0]["id"].as<std::string>());
            return sanctionJson(rows[0]);
        });
}

Json::Value SanctionService::approve(const AuthContext& context,
                                     const std::string& id,
                                     const Json::Value& body)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may approve sanctions");
    web::requireVerifiedMfa(context);
    const std::string note = web::requireString(body, "note", 5000);
    const std::int64_t requestedPenalty =
        web::optionalInt64(body, "penalty_minor", 0);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, member_id::text AS member_id, kind, "
                "status, proposed_minutes "
                "FROM member_sanctions WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                id,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SANCTION_NOT_FOUND", "Sanction not found");
            if (rows[0]["status"].as<std::string>() != "PROPOSED")
                throw web::ApiError(409, "SANCTION_NOT_PROPOSED",
                                    "Only a proposed sanction can be approved");
            const std::string kind = rows[0]["kind"].as<std::string>();
            const std::string memberId = rows[0]["member_id"].as<std::string>();
            const int duration = rows[0]["proposed_minutes"].as<int>();
            auto priorRows = transaction.execSqlSync(
                "SELECT count(*) AS total FROM member_sanctions "
                "WHERE organization_id = $1 AND member_id = $2 AND id <> $3 "
                "AND status IN ('ACTIVE','EXPIRED','APPEALED') "
                "AND decided_at IS NOT NULL",
                context.member.organizationId,
                memberId,
                id);
            const long long prior =
                priorRows.empty() ? 0 : priorRows[0]["total"].as<long long>();
            const long long cap = prior <= 1 ? 0 : prior == 2 ? 30 : prior == 3 ? 60 : 100;
            if (requestedPenalty > cap)
                throw web::ApiError(
                    422,
                    "PENALTY_EXCEEDS_SCHEDULE",
                    "The stated penalty exceeds the ordinary schedule for this violation count");
            transaction.execSqlSync(
                "UPDATE member_sanctions SET status = 'ACTIVE', approved_by = $2, "
                "decision_note = $3, decided_at = now(), starts_at = now(), "
                "ends_at = now() + make_interval(mins => $4), "
                "appeal_deadline = CASE WHEN $5 = 'SUSPENSION' "
                "  THEN now() + make_interval(mins => $4) + interval '7 days' "
                "  ELSE now() + interval '7 days' END WHERE id = $1",
                id,
                context.member.id,
                note,
                duration,
                kind);
            std::string penaltyLedger;
            if (requestedPenalty > 0)
            {
                LedgerTransactionSpec spec;
                spec.organizationId = context.member.organizationId;
                spec.kind = "ADJUSTMENT";
                spec.description = "Sanction penalty";
                spec.referenceType = "SANCTION_PENALTY";
                spec.referenceId = id;
                spec.createdBy = context.member.id;
                spec.postings = {
                    {memberWalletId(transaction,
                                    context.member.organizationId,
                                    memberId),
                     -requestedPenalty},
                    {systemWalletId(transaction,
                                    context.member.organizationId,
                                    "TREASURY"),
                     requestedPenalty}};
                penaltyLedger = postLedgerTransaction(transaction, spec);
                transaction.execSqlSync(
                    "UPDATE member_sanctions SET penalty_minor = $2, "
                    "penalty_ledger_transaction_id = $3 WHERE id = $1",
                    id,
                    requestedPenalty,
                    penaltyLedger);
            }
            if (kind == "SUSPENSION")
            {
                transaction.execSqlSync(
                    "UPDATE members SET status = 'SUSPENDED' WHERE id = $1 "
                    "AND organization_id = $2",
                    memberId,
                    context.member.organizationId);
                transaction.execSqlSync(
                    "DELETE FROM sessions WHERE member_id = $1", memberId);
            }
            Json::Value payload;
            payload["sanction_id"] = id;
            payload["kind"] = kind;
            payload["penalty_minor"] = static_cast<Json::Int64>(requestedPenalty);
            if (!penaltyLedger.empty())
                payload["penalty_ledger_transaction_id"] = penaltyLedger;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SANCTION_ACTIVATED",
                                             "sanction",
                                             id,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                memberId,
                "SANCTION",
                "A sanction was applied to your account",
                kind + ": " + note +
                    (requestedPenalty > 0
                         ? " Penalty: " + std::to_string(requestedPenalty) + " DC."
                         : ""),
                "sanction",
                id);
            auto updated = transaction.execSqlSync(
                sanctionSelect() + "WHERE s.id = $1", id);
            return sanctionJson(updated[0]);
        });
}

Json::Value SanctionService::reject(const AuthContext& context,
                                    const std::string& id,
                                    const Json::Value& body)
{
    if (!privileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A reviewer role is required");
    const std::string note = web::requireString(body, "note", 5000);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE member_sanctions SET status = 'REJECTED', "
                "decision_note = $2, decided_at = now() WHERE id = $1 "
                "AND organization_id = $3 AND status = 'PROPOSED' RETURNING id::text",
                id,
                note,
                context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "SANCTION_NOT_PROPOSED",
                                    "Only a proposed sanction can be rejected");
            auto rows = transaction.execSqlSync(
                sanctionSelect() + "WHERE s.id = $1", id);
            return sanctionJson(rows[0]);
        });
}

Json::Value SanctionService::appeal(const AuthContext& context,
                                    const std::string& id,
                                    const Json::Value& body)
{
    const std::string reason = web::requireString(body, "reason", 5000);
    const std::string evidence = web::optionalString(body, "evidence", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE member_sanctions SET status = 'APPEALED', "
                "appeal_reason = $2, appeal_evidence = $3 WHERE id = $1 "
                "AND organization_id = $4 AND member_id = $5 "
                "AND status IN ('ACTIVE','EXPIRED') "
                "AND (appeal_deadline IS NULL OR appeal_deadline >= now()) "
                "RETURNING id::text",
                id,
                reason,
                evidence,
                context.member.organizationId,
                context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "SANCTION_NOT_APPEALABLE",
                                    "The sanction is not open for appeal");
            auto rows = transaction.execSqlSync(
                sanctionSelect() + "WHERE s.id = $1", id);
            return sanctionJson(rows[0]);
        });
}

Json::Value SanctionService::decideAppeal(const AuthContext& context,
                                          const std::string& id,
                                          const Json::Value& body)
{
    if (!context.member.hasRole("ADMIN") &&
        !context.member.hasRole("EVALUATOR"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator or evaluator may decide appeals");
    const std::string decision =
        upperCopy(web::requireString(body, "decision", 20));
    if (decision != "UPHELD" && decision != "OVERTURNED")
        throw web::ApiError(400, "INVALID_FIELD", "invalid appeal decision");
    const std::string note = web::requireString(body, "note", 5000);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, member_id::text AS member_id, kind, "
                "status, proposed_by::text AS proposed_by, penalty_minor, "
                "penalty_refund_transaction_id::text AS penalty_refund "
                "FROM member_sanctions WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                id,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SANCTION_NOT_FOUND", "Sanction not found");
            if (rows[0]["status"].as<std::string>() != "APPEALED")
                throw web::ApiError(409, "SANCTION_NOT_APPEALED",
                                    "The sanction is not under appeal");
            if (rows[0]["member_id"].as<std::string>() == context.member.id ||
                rows[0]["proposed_by"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not decide their own sanction appeal");
            transaction.execSqlSync(
                "UPDATE member_sanctions SET status = $2, decision_note = $3, "
                "decided_at = now() WHERE id = $1",
                id,
                decision == "OVERTURNED" ? "OVERTURNED" : "ACTIVE",
                note);
            if (decision == "OVERTURNED")
            {
                reactivateIfClear(transaction,
                                  context.member.organizationId,
                                  rows[0]["member_id"].as<std::string>());
                const long long penalty =
                    rows[0]["penalty_minor"].as<long long>();
                if (penalty > 0 && rows[0]["penalty_refund"].isNull())
                {
                    LedgerTransactionSpec spec;
                    spec.organizationId = context.member.organizationId;
                    spec.kind = "REFUND";
                    spec.description = "Overturned sanction penalty refund";
                    spec.referenceType = "SANCTION_REFUND";
                    spec.referenceId = id;
                    spec.createdBy = context.member.id;
                    spec.postings = {
                        {systemWalletId(transaction,
                                        context.member.organizationId,
                                        "TREASURY"),
                         -penalty},
                        {memberWalletId(transaction,
                                        context.member.organizationId,
                                        rows[0]["member_id"].as<std::string>()),
                         penalty}};
                    const std::string refundLedger =
                        postLedgerTransaction(transaction, spec);
                    transaction.execSqlSync(
                        "UPDATE member_sanctions SET "
                        "penalty_refund_transaction_id = $2 WHERE id = $1",
                        id,
                        refundLedger);
                }
            }
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                rows[0]["member_id"].as<std::string>(),
                "SANCTION",
                "Sanction appeal decided",
                decision + ": " + note,
                "sanction",
                id);
            auto updated = transaction.execSqlSync(
                sanctionSelect() + "WHERE s.id = $1", id);
            return sanctionJson(updated[0]);
        });
}

int SanctionService::expireSanctions()
{
    auto due = infrastructure::Database::client().execSqlSync(
        "SELECT id::text AS id, organization_id::text AS organization_id, "
        "member_id::text AS member_id FROM member_sanctions "
        "WHERE status = 'ACTIVE' AND ends_at IS NOT NULL AND ends_at <= now() "
        "LIMIT 50");
    int expired = 0;
    for (const auto& row : due)
    {
        try
        {
            infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
                transaction.execSqlSync(
                    "UPDATE member_sanctions SET status = 'EXPIRED' "
                    "WHERE id = $1 AND status = 'ACTIVE'",
                    row["id"].as<std::string>());
                reactivateIfClear(transaction,
                                  row["organization_id"].as<std::string>(),
                                  row["member_id"].as<std::string>());
            });
            ++expired;
        }
        catch (const std::exception&)
        {
            // The next worker tick retries.
        }
    }
    return expired;
}

}  // namespace dcms::application
