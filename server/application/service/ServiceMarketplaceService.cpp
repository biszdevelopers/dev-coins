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

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value listingJson(const drogon::orm::Row& row)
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

std::string listingSelect()
{
    return "SELECT l.id::text AS id, l.title, l.scope, l.deliverable, "
           "l.completion_conditions, l.price_minor, l.status, "
           "m.username AS provider, l.provider_member_id::text AS provider_id, "
           "l.created_at::text AS created_at "
           "FROM service_listings l JOIN members m ON m.id = l.provider_member_id ";
}

Json::Value orderJson(const drogon::orm::Row& row)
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

std::string orderSelect()
{
    return "SELECT o.id::text AS id, o.listing_id::text AS listing_id, "
           "l.title, buyer.username AS buyer, provider.username AS provider, "
           "o.amount_minor, o.status, o.completion_note, o.dispute_reason, "
           "o.resolution_note, o.created_at::text AS created_at, "
           "o.delivered_at::text AS delivered_at, "
           "o.completed_at::text AS completed_at, "
           "o.resolved_at::text AS resolved_at "
           "FROM service_orders o "
           "JOIN service_listings l ON l.id = o.listing_id "
           "JOIN members buyer ON buyer.id = o.buyer_member_id "
           "JOIN members provider ON provider.id = o.provider_member_id ";
}

std::string settleOrder(infrastructure::Transaction& transaction,
                        const AuthContext& context,
                        const std::string& orderId,
                        bool release)
{
    auto rows = transaction.execSqlSync(
        "SELECT o.id::text AS id, o.organization_id::text AS organization_id, "
        "o.listing_id::text AS listing_id, "
        "o.buyer_member_id::text AS buyer_id, "
        "o.provider_member_id::text AS provider_id, o.amount_minor, "
        "o.escrow_id::text AS escrow_id, o.status, l.title "
        "FROM service_orders o JOIN service_listings l ON l.id = o.listing_id "
        "WHERE o.id = $1 AND o.organization_id = $2 FOR UPDATE OF o",
        orderId,
        context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "SERVICE_ORDER_NOT_FOUND",
                            "Service order not found");
    const auto& order = rows[0];
    const std::string status = order["status"].as<std::string>();
    if (release && status != "DELIVERED" && status != "DISPUTED")
        throw web::ApiError(409, "SERVICE_ORDER_NOT_DELIVERED",
                            "Only a delivered or disputed order can release payment");
    if (!release && status != "DISPUTED")
        throw web::ApiError(409, "SERVICE_ORDER_NOT_DISPUTED",
                            "Only a disputed order can be refunded");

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
    transaction.execSqlSync(
        "UPDATE escrows SET status = $2, settled_at = now() WHERE id = $1",
        order["escrow_id"].as<std::string>(),
        release ? "RELEASED" : "REFUNDED");
    transaction.execSqlSync(
        "UPDATE service_orders SET status = $2, ledger_transaction_id = $3, "
        "completed_at = CASE WHEN $2 = 'COMPLETED' THEN now() ELSE completed_at END, "
        "resolved_at = CASE WHEN $2 = 'REFUNDED' THEN now() ELSE resolved_at END "
        "WHERE id = $1",
        orderId,
        release ? "COMPLETED" : "REFUNDED",
        ledgerId);
    transaction.execSqlSync(
        "UPDATE service_listings SET status = $2 WHERE id = $1",
        order["listing_id"].as<std::string>(),
        release ? "COMPLETED" : "CANCELLED");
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
    auto rows = infrastructure::Database::client().execSqlSync(
        listingSelect() +
            "WHERE l.organization_id = $1 AND "
            "(l.status = 'OPEN' OR l.provider_member_id = $2 OR $3::bool) "
            "ORDER BY l.status, l.created_at DESC LIMIT 200",
        context.member.organizationId,
        context.member.id,
        canSeeAll);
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
            auto inserted = transaction.execSqlSync(
                "INSERT INTO service_listings "
                "(organization_id, provider_member_id, title, scope, deliverable, "
                " completion_conditions, price_minor, policy_attested) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, true) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                context.member.id,
                title,
                scope,
                deliverable,
                conditions,
                price);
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
            auto rows = transaction.execSqlSync(
                listingSelect() + "WHERE l.id = $1",
                inserted[0]["id"].as<std::string>());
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
            auto updated = transaction.execSqlSync(
                "UPDATE service_listings SET status = 'CANCELLED' "
                "WHERE id = $1 AND organization_id = $2 "
                "AND provider_member_id = $3 AND status = 'OPEN' "
                "RETURNING id::text",
                listingId,
                context.member.organizationId,
                context.member.id);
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
            auto rows = transaction.execSqlSync(
                listingSelect() + "WHERE l.id = $1", listingId);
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
            auto listings = transaction.execSqlSync(
                "SELECT id::text AS id, provider_member_id::text AS provider_id, "
                "title, price_minor, status FROM service_listings "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                listingId,
                context.member.organizationId);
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
            auto inserted = transaction.execSqlSync(
                "INSERT INTO service_orders "
                "(organization_id, listing_id, buyer_member_id, "
                " provider_member_id, amount_minor) "
                "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id",
                context.member.organizationId,
                listingId,
                context.member.id,
                listing["provider_id"].as<std::string>(),
                listing["price_minor"].as<std::int64_t>());
            if (inserted.empty())
                throw web::ApiError(500, "SERVICE_ORDER_FAILED",
                                    "Could not create the service order");
            const std::string orderId = inserted[0]["id"].as<std::string>();
            auto escrow = transaction.execSqlSync(
                "INSERT INTO escrows "
                "(organization_id, kind, buyer_id, seller_id, amount, status, "
                " reference_type, reference_id) "
                "VALUES ($1, 'SERVICE', $2, $3, $4, 'HELD', 'SERVICE_ORDER', $5) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                context.member.id,
                listing["provider_id"].as<std::string>(),
                listing["price_minor"].as<std::int64_t>(),
                orderId);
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
            transaction.execSqlSync(
                "UPDATE service_orders SET escrow_id = $2, "
                "ledger_transaction_id = $3 WHERE id = $1",
                orderId,
                escrow[0]["id"].as<std::string>(),
                ledgerId);
            transaction.execSqlSync(
                "UPDATE service_listings SET status = 'ACCEPTED' WHERE id = $1",
                listingId);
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
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1", orderId);
            return orderJson(rows[0]);
        });
}

Json::Value ServiceMarketplaceService::orders(const AuthContext& context)
{
    const bool canSeeAll = reviewer(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        orderSelect() +
            "WHERE o.organization_id = $1 AND "
            "(o.buyer_member_id = $2 OR o.provider_member_id = $2 OR $3::bool) "
            "ORDER BY o.created_at DESC LIMIT 200",
        context.member.organizationId,
        context.member.id,
        canSeeAll);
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
            auto updated = transaction.execSqlSync(
                "UPDATE service_orders SET status = 'DELIVERED', "
                "delivered_at = now(), completion_note = $3 "
                "WHERE id = $1 AND organization_id = $2 "
                "AND provider_member_id = $4 AND status = 'HELD' "
                "RETURNING id::text",
                orderId,
                context.member.organizationId,
                note,
                context.member.id);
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
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1", orderId);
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
            return settleOrder(transaction, context, orderId, true);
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
            auto updated = transaction.execSqlSync(
                "UPDATE service_orders SET status = 'DISPUTED', dispute_reason = $3 "
                "WHERE id = $1 AND organization_id = $2 "
                "AND (buyer_member_id = $4 OR provider_member_id = $4) "
                "AND status IN ('HELD','DELIVERED') RETURNING id::text",
                orderId,
                context.member.organizationId,
                reason,
                context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "SERVICE_ORDER_NOT_DISPUTABLE",
                                    "Only an active order you are party to can be disputed");
            transaction.execSqlSync(
                "UPDATE service_listings SET status = 'DISPUTED' "
                "WHERE id = (SELECT listing_id FROM service_orders WHERE id = $1)",
                orderId);
            Json::Value payload;
            payload["order_id"] = orderId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "SERVICE_ORDER_DISPUTED",
                                             "service_order",
                                             orderId,
                                             payload);
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1", orderId);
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
                settleOrder(transaction, context, orderId, decision == "RELEASE");
            transaction.execSqlSync(
                "UPDATE service_orders SET resolution_note = $2 WHERE id = $1",
                orderId,
                note);
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1", orderId);
            return orderJson(rows[0]);
        });
}

}  // namespace dcms::application
