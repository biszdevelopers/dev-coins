#include "application/abuse/AbuseFlagService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/AbuseFlagServiceRepository.h"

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

std::string nullableText(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? std::string()
                                : row[column].as<std::string>();
}

int scanDuplicateEvidence(infrastructure::Transaction& transaction,
                          const std::string& organizationId)
{
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::selectEvidenceItems(transaction, organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string sha = row["sha256"].as<std::string>();
        const std::string details =
            std::to_string(row["copies"].as<int>()) +
            " stored evidence items share SHA-256 " + sha +
            ". Review whether the duplication is legitimate.";
        auto result = infrastructure::repositories::AbuseFlagServiceRepository::insertAbuseFlags(transaction, organizationId, sha, details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanCircularTransfers(infrastructure::Transaction& transaction,
                          const std::string& organizationId)
{
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::withQuery3(transaction, organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["sender_username"].as<std::string>() + " and " +
            row["receiver_username"].as<std::string>() +
            " transferred DC in both directions inside 24 hours (" +
            std::to_string(row["round_trips"].as<int>()) +
            " matched round trips). Review the intent.";
        auto result = infrastructure::repositories::AbuseFlagServiceRepository::insertAbuseFlags2(transaction, organizationId, row["pair_key"].as<std::string>(), details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanRapidResale(infrastructure::Transaction& transaction,
                    const std::string& organizationId)
{
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::selectCardListings(transaction, organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["username"].as<std::string>() + " bought " +
            row["card_name"].as<std::string>() + " and relisted the same design at " +
            row["relisted_at"].as<std::string>() +
            ". Check for wash trading or an inventory error.";
        auto result = infrastructure::repositories::AbuseFlagServiceRepository::insertAbuseFlags3(transaction, organizationId, row["member_id"].as<std::string>(), row["listing_id"].as<std::string>(), details);
        if (!result.empty())
            ++inserted;
    }
    return inserted;
}

int scanCircularCardTrades(infrastructure::Transaction& transaction,
                           const std::string& organizationId)
{
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::selectCardListings2(transaction, organizationId);
    int inserted = 0;
    for (const auto& row : rows)
    {
        const std::string details =
            row["seller_username"].as<std::string>() + " and " +
            row["buyer_username"].as<std::string>() +
            " bought and sold cards to each other inside 24 hours (" +
            std::to_string(row["round_trips"].as<int>()) +
            " matched resales). Check for wash trading or artificial volume.";
        auto result = infrastructure::repositories::AbuseFlagServiceRepository::insertAbuseFlags4(transaction, organizationId, row["pair_key"].as<std::string>(), details);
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

Json::Value flagJson(const dcms::infrastructure::Row& row)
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


Json::Value loadFlag(infrastructure::Transaction& transaction,
                     const std::string& organizationId,
                     const std::string& id)
{
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::query9(transaction, id, organizationId);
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
    auto rows = infrastructure::repositories::AbuseFlagServiceRepository::query10(infrastructure::Database::client(), context.member.organizationId);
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
            auto existing = infrastructure::repositories::AbuseFlagServiceRepository::selectAbuseFlags(transaction, id, context.member.organizationId);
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
            infrastructure::repositories::AbuseFlagServiceRepository::updateAbuseFlags(transaction, id, status, context.member.id, note);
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
    auto organizations = infrastructure::repositories::AbuseFlagServiceRepository::selectOrganizations(infrastructure::Database::client());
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
