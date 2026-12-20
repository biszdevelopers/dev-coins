#include "application/service/ServiceMarketplaceService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/ServiceMarketplaceServiceRepository.h"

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

bool resolver(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("EVALUATOR");
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value listingJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["scope"] = row["scope"].as<std::string>();
    item["deliverable"] = row["deliverable"].as<std::string>();
    item["completion_conditions"] =
        row["completion_conditions"].as<std::string>();
    item["price_minor"] =
        static_cast<Json::Int64>(row["price_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["provider"] = row["provider"].as<std::string>();
    item["provider_id"] = row["provider_id"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}


Json::Value orderJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["listing_id"] = row["listing_id"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["buyer"] = row["buyer"].as<std::string>();
    item["provider"] = row["provider"].as<std::string>();
    item["amount_minor"] =
        static_cast<Json::Int64>(row["amount_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["completion_note"] = row["completion_note"].as<std::string>();
    item["dispute_reason"] = row["dispute_reason"].as<std::string>();
    item["resolution_note"] = row["resolution_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["delivered_at"] = nullable(row, "delivered_at");
    item["completed_at"] = nullable(row, "completed_at");
    item["resolved_at"] = nullable(row, "resolved_at");
    return item;
}


std::string settleOrder(infrastructure::Transaction& transaction,
                        const AuthContext& context,
                        const std::string& orderId,
                        bool release,
                        bool resolution)
{
    auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::selectServiceOrders(transaction, orderId, context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const auto& order = rows[0];
    if (resolution &&
        (order["buyer_id"].as<std::string>() == context.member.id ||
         order["provider_id"].as<std::string>() == context.member.id))
        throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                            "A party to the order may not resolve its dispute");
    if (!resolution &&
        order["buyer_id"].as<std::string>() != context.member.id)
        throw web::ApiError(403, "FORBIDDEN",
                            "Only the buyer can complete a delivered order");
    const std::string status = order["status"].as<std::string>();
    if (resolution)
    {
        if (status != "DISPUTED")
            throw web::ApiError(409, "SERVICE_ORDER_NOT_DISPUTED",
                                "Only a disputed order can be resolved");
    }
    else if (release && status != "DELIVERED")
        throw web::ApiError(409, "SERVICE_ORDER_NOT_DELIVERED",
                            "Only a delivered order can release payment");

    const std::string organizationId = context.member.organizationId;
    const std::string escrowWallet =
        systemWalletId(transaction, organizationId, "ESCROW");
    const std::string recipientWallet =
        release ? memberWalletId(transaction,
                                 organizationId,
                                 order["provider_id"].as<std::string>())
                : memberWalletId(transaction,
                                 organizationId,
                                 order["buyer_id"].as<std::string>());
    LedgerTransactionSpec spec;
    spec.organizationId = organizationId;
    spec.kind = release ? "ESCROW_RELEASE" : "REFUND";
    spec.description = release ? "Service completed: " + order["title"].as<std::string>()
                               : "Service refund: " + order["title"].as<std::string>();
    spec.referenceType = "SERVICE_ORDER";
    spec.referenceId = orderId;
    spec.createdBy = context.member.id;
    spec.postings = {
        {escrowWallet, -order["amount_minor"].as<std::int64_t>()},
        {recipientWallet, order["amount_minor"].as<std::int64_t>()}};
    const std::string ledgerId = postLedgerTransaction(transaction, spec);
    infrastructure::repositories::ServiceMarketplaceServiceRepository::updateEscrows(transaction, order["escrow_id"].as<std::string>(), release ? "RELEASED" : "REFUNDED");
    infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceOrders(transaction, orderId, release ? "COMPLETED" : "REFUNDED", ledgerId);
    infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceListings(transaction, order["listing_id"].as<std::string>(), release ? "COMPLETED" : "CANCELLED");
    Json::Value payload;
    payload["order_id"] = orderId;
    payload["released"] = release;
    payload["ledger_transaction_id"] = ledgerId;
    infrastructure::appendAuditEvent(transaction,
                                     organizationId,
                                     context.member.id,
                                     release ? "SERVICE_ORDER_COMPLETED"
                                             : "SERVICE_ORDER_REFUNDED",
                                     "service_order",
                                     orderId,
                                     payload);
    NotificationService::notify(
        transaction,
        organizationId,
        release ? order["provider_id"].as<std::string>()
                : order["buyer_id"].as<std::string>(),
        "SERVICE",
        release ? "Service payment released" : "Service payment refunded",
        order["title"].as<std::string>(),
        "service_order",
        orderId);
    return ledgerId;
}

}  // namespace

Json::Value ServiceMarketplaceService::listings(const AuthContext& context)
{
    const bool canSeeAll = reviewer(context);
    auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query5(infrastructure::Database::client(), context.member.organizationId, context.member.id, canSeeAll);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(listingJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_review"] = reviewer(context);
    return result;
}

Json::Value ServiceMarketplaceService::createListing(
    const AuthContext& context, const Json::Value& body)
{
    const std::string title = web::requireString(body, "title", 200);
    const std::string scope = web::requireString(body, "scope", 5000);
    const std::string deliverable =
        web::requireString(body, "deliverable", 5000);
    const std::string conditions =
        web::requireString(body, "completion_conditions", 5000);
    const std::int64_t price = web::requireInt64(body, "price_minor", 1);
    if (price > 1000000000000000LL)
        throw web::ApiError(400, "INVALID_FIELD", "price is too large");
    if (body["policy_attested"].asBool() != true)
        throw web::ApiError(422, "POLICY_ATTESTATION_REQUIRED",
                            "The provider must attest that the service does not complete graded schoolwork and is not unsafe or harassing");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = infrastructure::repositories::ServiceMarketplaceServiceRepository::insertServiceListings(transaction, context.member.organizationId, context.member.id, title, scope, deliverable, conditions, price);
            if (inserted.empty())
                throw web::ApiError(500, "SERVICE_LISTING_FAILED",
                                    "Could not create the service listing");
            Json::Value payload;
            payload["listing_id"] = inserted[0]["id"].as<std::string>();
            payload["price_minor"] = static_cast<Json::Int64>(price);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_LISTING_CREATED",
                                             "service_listing",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query7(transaction, inserted[0]["id"].as<std::string>());
            return listingJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::cancelListing(
    const AuthContext& context, const std::string& listingId)
{
    if (!std::regex_match(listingId, kIdPattern))
        throw web::ApiError(404, "SERVICE_LISTING_NOT_FOUND",
                            "Service listing not found");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceListings2(transaction, listingId, context.member.organizationId, context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "SERVICE_LISTING_NOT_CANCELLABLE",
                                    "Only your open listing can be cancelled");
            Json::Value payload;
            payload["listing_id"] = listingId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_LISTING_CANCELLED",
                                             "service_listing",
                                             listingId,
                                             payload);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query9(transaction, listingId);
            return listingJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::openOrder(
    const AuthContext& context, const std::string& listingId)
{
    if (!std::regex_match(listingId, kIdPattern))
        throw web::ApiError(404, "SERVICE_LISTING_NOT_FOUND",
                            "Service listing not found");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto listings = infrastructure::repositories::ServiceMarketplaceServiceRepository::selectServiceListings(transaction, listingId, context.member.organizationId);
            if (listings.empty())
                throw web::ApiError(404, "SERVICE_LISTING_NOT_FOUND",
                                    "Service listing not found");
            const auto& listing = listings[0];
            if (listing["status"].as<std::string>() != "OPEN")
                throw web::ApiError(409, "SERVICE_LISTING_NOT_OPEN",
                                    "The service listing is not open");
            if (listing["provider_id"].as<std::string>() == context.member.id)
                throw web::ApiError(422, "SELF_SERVICE",
                                    "A provider cannot buy their own service");
            auto inserted = infrastructure::repositories::ServiceMarketplaceServiceRepository::insertServiceOrders(transaction, context.member.organizationId, listingId, context.member.id, listing["provider_id"].as<std::string>(), listing["price_minor"].as<std::int64_t>());
            if (inserted.empty())
                throw web::ApiError(500, "SERVICE_ORDER_FAILED",
                                    "Could not create the service order");
            const std::string orderId = inserted[0]["id"].as<std::string>();
            auto escrow = infrastructure::repositories::ServiceMarketplaceServiceRepository::insertEscrows(transaction, context.member.organizationId, context.member.id, listing["provider_id"].as<std::string>(), listing["price_minor"].as<std::int64_t>(), orderId);
            if (escrow.empty())
                throw std::runtime_error("service escrow insert failed");
            LedgerTransactionSpec spec;
            spec.organizationId = context.member.organizationId;
            spec.kind = "ESCROW_HOLD";
            spec.description = "Service order: " + listing["title"].as<std::string>();
            spec.referenceType = "SERVICE_ORDER";
            spec.referenceId = orderId;
            spec.createdBy = context.member.id;
            spec.postings = {
                {memberWalletId(transaction,
                                context.member.organizationId,
                                context.member.id),
                 -listing["price_minor"].as<std::int64_t>()},
                {systemWalletId(transaction,
                                context.member.organizationId,
                                "ESCROW"),
                 listing["price_minor"].as<std::int64_t>()}};
            const std::string ledgerId = postLedgerTransaction(transaction, spec);
            infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceOrders2(transaction, orderId, escrow[0]["id"].as<std::string>(), ledgerId);
            infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceListings3(transaction, listingId);
            Json::Value payload;
            payload["order_id"] = orderId;
            payload["listing_id"] = listingId;
            payload["amount_minor"] =
                static_cast<Json::Int64>(listing["price_minor"].as<std::int64_t>());
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_ORDER_OPENED",
                                             "service_order",
                                             orderId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                listing["provider_id"].as<std::string>(),
                "SERVICE",
                "A service was ordered",
                listing["title"].as<std::string>(),
                "service_order",
                orderId);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query15(transaction, orderId);
            return orderJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::orders(const AuthContext& context)
{
    const bool canSeeAll = reviewer(context);
    auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query16(infrastructure::Database::client(), context.member.organizationId, context.member.id, canSeeAll);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(orderJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_resolve"] = resolver(context);
    return result;
}

Json::Value ServiceMarketplaceService::deliver(
    const AuthContext& context,
    const std::string& orderId,
    const Json::Value& body)
{
    if (!std::regex_match(orderId, kIdPattern))
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const std::string note = web::optionalString(body, "note");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceOrders3(transaction, orderId, context.member.organizationId, note, context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "SERVICE_ORDER_NOT_DELIVERABLE",
                                    "Only your held order can be marked delivered");
            Json::Value payload;
            payload["order_id"] = orderId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_ORDER_DELIVERED",
                                             "service_order",
                                             orderId,
                                             payload);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query18(transaction, orderId);
            return orderJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::complete(
    const AuthContext& context, const std::string& orderId)
{
    if (!std::regex_match(orderId, kIdPattern))
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const std::string ledgerId = infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) {
            return settleOrder(transaction, context, orderId, true, false);
        });
    Json::Value result;
    result["order_id"] = orderId;
    result["status"] = "COMPLETED";
    result["ledger_transaction_id"] = ledgerId;
    return result;
}

Json::Value ServiceMarketplaceService::dispute(
    const AuthContext& context,
    const std::string& orderId,
    const Json::Value& body)
{
    if (!std::regex_match(orderId, kIdPattern))
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const std::string reason = web::requireString(body, "reason", 5000);
    if (reason.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The dispute reason must be at least 20 characters");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceOrders4(transaction, orderId, context.member.organizationId, reason, context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "SERVICE_ORDER_NOT_DISPUTABLE",
                                    "Only an active order you are party to can be disputed");
            infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceListings4(transaction, orderId);
            Json::Value payload;
            payload["order_id"] = orderId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_ORDER_DISPUTED",
                                             "service_order",
                                             orderId,
                                             payload);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query21(transaction, orderId);
            return orderJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::resolve(
    const AuthContext& context,
    const std::string& orderId,
    const Json::Value& body)
{
    if (!resolver(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator or evaluator may resolve service disputes");
    web::requireVerifiedMfa(context);
    if (!std::regex_match(orderId, kIdPattern))
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const std::string decision =
        upperCopy(web::requireString(body, "decision", 20));
    if (decision != "RELEASE" && decision != "REFUND")
        throw web::ApiError(400, "INVALID_FIELD",
                            "decision must be RELEASE or REFUND");
    const std::string note = web::requireString(body, "note", 2000);
    if (note.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The resolution note must be at least 10 characters");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const std::string ledgerId =
                settleOrder(transaction, context, orderId,
                            decision == "RELEASE", true);
            infrastructure::repositories::ServiceMarketplaceServiceRepository::updateServiceOrders5(transaction, orderId, note);
            auto rows = infrastructure::repositories::ServiceMarketplaceServiceRepository::query23(transaction, orderId);
            return orderJson(rows[0]);
        });
}

}  // namespace dcms::application
