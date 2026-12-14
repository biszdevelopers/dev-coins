#include "application/abuse/AbuseFlagService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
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

bool reviewer(const AuthContext& context)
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

std::string nullableText(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? std::string()
                                : row[column].as<std::string>();
}

int scanDuplicateEvidence(infrastructure::Transaction& transaction,
                          const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT sha256, COUNT(*) AS copies, "
        "string_agg(id::text, ',' ORDER BY created_at) AS ids "
        "FROM evidence_items WHERE organization_id = $1 "
        "AND status <> 'DELETED' GROUP BY sha256 HAVING COUNT(*) > 1",
        organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string sha = row["sha256"].as<std::string>();
        const std::string details =
            std::to_string(row["copies"].as<int>()) +
            " stored evidence items share SHA-256 " + sha +
            ". Review whether the duplication is legitimate.";
        auto result = transaction.execSqlSync(
            "INSERT INTO abuse_flags "
            "(organization_id, kind, severity, reference_type, reference_id, details) "
            "VALUES ($1, 'DUPLICATE_EVIDENCE', 'MEDIUM', 'EVIDENCE_SHA256', $2, $3) "
            "ON CONFLICT (organization_id, kind, reference_type, reference_id) "
            "DO NOTHING RETURNING id::text",
            organizationId,
            sha,
            details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanCircularTransfers(infrastructure::Transaction& transaction,
                          const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "WITH transfers AS ("
        "  SELECT t.id AS transaction_id, t.created_at, "
        "         sender.owner_member_id AS sender, "
        "         receiver.owner_member_id AS receiver "
        "  FROM ledger_transactions t "
        "  JOIN ledger_entries debit ON debit.transaction_id = t.id "
        "    AND debit.amount < 0 "
        "  JOIN wallets sender ON sender.id = debit.wallet_id "
        "    AND sender.kind = 'MEMBER' "
        "  JOIN ledger_entries credit ON credit.transaction_id = t.id "
        "    AND credit.amount > 0 "
        "  JOIN wallets receiver ON receiver.id = credit.wallet_id "
        "    AND receiver.kind = 'MEMBER' "
        "  WHERE t.organization_id = $1 AND t.kind = 'TRANSFER'"
        ") "
        "SELECT a.sender::text AS sender, a.receiver::text AS receiver, "
        "       LEAST(a.sender::text, a.receiver::text) || ':' || "
        "       GREATEST(a.sender::text, a.receiver::text) AS pair_key, "
        "       sa.username AS sender_username, "
        "       sb.username AS receiver_username, "
        "       COUNT(DISTINCT a.transaction_id) AS round_trips "
        "FROM transfers a "
        "JOIN transfers b ON b.sender = a.receiver AND b.receiver = a.sender "
        "  AND b.created_at > a.created_at "
        "  AND b.created_at <= a.created_at + interval '24 hours' "
        "JOIN members sa ON sa.id = a.sender "
        "JOIN members sb ON sb.id = a.receiver "
        "GROUP BY a.sender, a.receiver, sa.username, sb.username",
        organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["sender_username"].as<std::string>() + " and " +
            row["receiver_username"].as<std::string>() +
            " transferred DC in both directions inside 24 hours (" +
            std::to_string(row["round_trips"].as<int>()) +
            " matched round trips). Review the intent.";
        auto result = transaction.execSqlSync(
            "INSERT INTO abuse_flags "
            "(organization_id, kind, severity, reference_type, reference_id, details) "
            "VALUES ($1, 'CIRCULAR_TRANSFER', 'MEDIUM', 'MEMBER_PAIR', $2, $3) "
            "ON CONFLICT (organization_id, kind, reference_type, reference_id) "
            "DO NOTHING RETURNING id::text",
            organizationId,
            row["pair_key"].as<std::string>(),
            details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanRapidResale(infrastructure::Transaction& transaction,
                    const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT l2.id::text AS listing_id, l1.buyer_member_id::text AS member_id, "
        "       m.username, d.name AS card_name, "
        "       l1.sold_at::text AS sold_at, l2.created_at::text AS relisted_at "
        "FROM card_listings l1 "
        "JOIN card_instances i1 ON i1.id = l1.instance_id "
        "JOIN card_listings l2 ON l2.organization_id = l1.organization_id "
        "  AND l2.seller_member_id = l1.buyer_member_id "
        "JOIN card_instances i2 ON i2.id = l2.instance_id "
        "  AND i2.definition_id = i1.definition_id "
        "JOIN card_definitions d ON d.id = i1.definition_id "
        "JOIN members m ON m.id = l1.buyer_member_id "
        "WHERE l1.organization_id = $1 AND l1.status = 'SOLD' "
        "AND l1.buyer_member_id IS NOT NULL AND l1.sold_at IS NOT NULL "
        "AND l2.created_at > l1.sold_at "
        "AND l2.created_at <= l1.sold_at + interval '24 hours' "
        "LIMIT 100",
        organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["username"].as<std::string>() + " bought " +
            row["card_name"].as<std::string>() + " and relisted the same design at " +
            row["relisted_at"].as<std::string>() +
            ". Check for wash trading or an inventory error.";
        auto result = transaction.execSqlSync(
            "INSERT INTO abuse_flags "
            "(organization_id, kind, severity, subject_member_id, "
            " reference_type, reference_id, details) "
            "VALUES ($1, 'RAPID_CARD_RESALE', 'LOW', "
            "        NULLIF($2, '')::uuid, 'CARD_LISTING', $3, $4) "
            "ON CONFLICT (organization_id, kind, reference_type, reference_id) "
            "DO NOTHING RETURNING id::text",
            organizationId,
            row["member_id"].as<std::string>(),
            row["listing_id"].as<std::string>(),
            details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanCircularCardTrades(infrastructure::Transaction& transaction,
                           const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT a.seller_member_id::text AS seller, "
        "a.buyer_member_id::text AS buyer, "
        "seller.username AS seller_username, buyer.username AS buyer_username, "
        "LEAST(a.seller_member_id::text, a.buyer_member_id::text) || ':' || "
        "GREATEST(a.seller_member_id::text, a.buyer_member_id::text) AS pair_key, "
        "COUNT(DISTINCT a.id) AS round_trips "
        "FROM card_listings a "
        "JOIN card_listings b ON b.organization_id = a.organization_id "
        "  AND b.seller_member_id = a.buyer_member_id "
        "  AND b.buyer_member_id = a.seller_member_id "
        "  AND b.sold_at > a.sold_at "
        "  AND b.sold_at <= a.sold_at + interval '24 hours' "
        "JOIN members seller ON seller.id = a.seller_member_id "
        "JOIN members buyer ON buyer.id = a.buyer_member_id "
        "WHERE a.organization_id = $1 AND a.status = 'SOLD' "
        "  AND b.status = 'SOLD' "
        "GROUP BY a.seller_member_id, a.buyer_member_id, "
        "seller.username, buyer.username",
        organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["seller_username"].as<std::string>() + " and " +
            row["buyer_username"].as<std::string>() +
            " bought and sold cards to each other inside 24 hours (" +
            std::to_string(row["round_trips"].as<int>()) +
            " matched resales). Check for wash trading or artificial volume.";
        auto result = transaction.execSqlSync(
            "INSERT INTO abuse_flags "
            "(organization_id, kind, severity, reference_type, reference_id, details) "
            "VALUES ($1, 'CIRCULAR_CARD_TRADE', 'MEDIUM', 'MEMBER_PAIR', $2, $3) "
            "ON CONFLICT (organization_id, kind, reference_type, reference_id) "
            "DO NOTHING RETURNING id::text",
            organizationId,
            row["pair_key"].as<std::string>(),
            details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int detect(infrastructure::Transaction& transaction,
           const std::string& organizationId)
{
    return scanDuplicateEvidence(transaction, organizationId) +
           scanCircularTransfers(transaction, organizationId) +
           scanRapidResale(transaction, organizationId) +
           scanCircularCardTrades(transaction, organizationId);
}

Json::Value flagJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["severity"] = row["severity"].as<std::string>();
    item["subject_member_id"] = row["subject_member_id"].isNull()
                                    ? Json::Value::null
                                    : Json::Value(row["subject_member_id"].as<std::string>());
    item["subject_username"] = row["subject_username"].isNull()
                                   ? Json::Value::null
                                   : Json::Value(row["subject_username"].as<std::string>());
    item["reference_type"] = row["reference_type"].as<std::string>();
    item["reference_id"] = row["reference_id"].as<std::string>();
    item["details"] = row["details"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["reviewed_by"] = row["reviewed_by"].isNull()
                              ? Json::Value::null
                              : Json::Value(row["reviewed_by"].as<std::string>());
    item["reviewed_at"] = row["reviewed_at"].isNull()
                              ? Json::Value::null
                              : Json::Value(row["reviewed_at"].as<std::string>());
    item["review_note"] = row["review_note"].as<std::string>();
    return item;
}

std::string flagSelect()
{
    return "SELECT f.id::text AS id, f.kind, f.severity, "
           "f.subject_member_id::text AS subject_member_id, "
           "subject.username AS subject_username, f.reference_type, "
           "f.reference_id, f.details, f.status, f.created_at::text AS created_at, "
           "reviewer.username AS reviewed_by, "
           "f.reviewed_at::text AS reviewed_at, f.review_note "
           "FROM abuse_flags f "
           "LEFT JOIN members subject ON subject.id = f.subject_member_id "
           "LEFT JOIN members reviewer ON reviewer.id = f.reviewed_by ";
}

Json::Value loadFlag(infrastructure::Transaction& transaction,
                     const std::string& organizationId,
                     const std::string& id)
{
    auto rows = transaction.execSqlSync(
        flagSelect() + "WHERE f.id = $1 AND f.organization_id = $2",
        id,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "FLAG_NOT_FOUND", "Review flag not found");
    return flagJson(rows[0]);
}

void requireReviewer(const AuthContext& context)
{
    if (!reviewer(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator, evaluator, or auditor may review flags");
}

}  // namespace

Json::Value AbuseFlagService::list(const AuthContext& context)
{
    requireReviewer(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        flagSelect() +
            "WHERE f.organization_id = $1 "
            "ORDER BY (f.status = 'OPEN') DESC, f.created_at DESC LIMIT 200",
        context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(flagJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_review"] = true;
    return result;
}

Json::Value AbuseFlagService::scan(const AuthContext& context)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may run the abuse scan");
    web::requireVerifiedMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const int inserted = detect(transaction, context.member.organizationId);
            Json::Value payload;
            payload["flags_created"] = inserted;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ABUSE_SCAN",
                                             "organization",
                                             context.member.organizationId,
                                             payload);
            Json::Value result;
            result["flags_created"] = inserted;
            return result;
        });
}

Json::Value AbuseFlagService::review(const AuthContext& context,
                                     const std::string& id,
                                     const Json::Value& body)
{
    requireReviewer(context);
    if (!std::regex_match(id, kIdPattern))
        throw web::ApiError(404, "FLAG_NOT_FOUND", "Review flag not found");
    const std::string status =
        upperCopy(web::requireString(body, "status", 20));
    if (status != "REVIEWED" && status != "DISMISSED")
        throw web::ApiError(400, "INVALID_FIELD",
                            "status must be REVIEWED or DISMISSED");
    const std::string note = web::requireString(body, "note", 2000);
    if (note.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The review note must be at least 10 characters");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = transaction.execSqlSync(
                "SELECT subject_member_id::text AS subject_member_id, status "
                "FROM abuse_flags WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                id,
                context.member.organizationId);
            if (existing.empty())
                throw web::ApiError(404, "FLAG_NOT_FOUND", "Review flag not found");
            if (existing[0]["status"].as<std::string>() != "OPEN")
                throw web::ApiError(409, "FLAG_ALREADY_REVIEWED",
                                    "The flag has already been reviewed");
            if (!existing[0]["subject_member_id"].isNull() &&
                existing[0]["subject_member_id"].as<std::string>() ==
                    context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not review a flag about themselves");
            transaction.execSqlSync(
                "UPDATE abuse_flags SET status = $2, reviewed_by = $3, "
                "review_note = $4, reviewed_at = now() "
                "WHERE id = $1 AND status = 'OPEN'",
                id,
                status,
                context.member.id,
                note);
            Json::Value payload;
            payload["flag_id"] = id;
            payload["status"] = status;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ABUSE_FLAG_REVIEWED",
                                             "abuse_flag",
                                             id,
                                             payload);
            return loadFlag(transaction, context.member.organizationId, id);
        });
}

int AbuseFlagService::scanDue()
{
    auto organizations = infrastructure::Database::client().execSqlSync(
        "SELECT id::text AS id FROM organizations ORDER BY created_at LIMIT 50");
    int total = 0;
    for (const auto& organization : organizations)
    {
        try
        {
            total += infrastructure::inTransaction(
                [&](infrastructure::Transaction& transaction) {
                    return detect(transaction,
                                  organization["id"].as<std::string>());
                });
        }
        catch (const std::exception&)
        {
            // The next scheduler tick retries this organization.
        }
    }
    return total;
}

}  // namespace dcms::application
