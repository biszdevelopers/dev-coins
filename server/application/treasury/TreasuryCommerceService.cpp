#include "application/treasury/TreasuryCommerceService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/TreasuryCommerceServiceRepository.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
constexpr std::int64_t kMaximumMinor = 100000000000LL;

bool treasuryAdmin(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("MARKET_ADMIN");
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

void requireTreasuryAdmin(const AuthContext& context)
{
    if (!treasuryAdmin(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A treasury administrator role is required");
}

void requireTreasuryAdminWithMfa(const AuthContext& context)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
}

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value supplierJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["name"] = row["name"].as<std::string>();
    item["contact"] = row["contact"].as<std::string>();
    item["notes"] = row["notes"].as<std::string>();
    item["active"] = row["active"].as<bool>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

Json::Value procurementJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["category_code"] = row["category_code"].as<std::string>();
    item["category_name"] = row["category_name"].as<std::string>();
    item["supplier_id"] = nullable(row, "supplier_id");
    item["supplier_name"] = nullable(row, "supplier_name");
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["quantity"] = row["quantity"].as<int>();
    item["estimated_cost_usd_cents"] =
        static_cast<Json::Int64>(row["estimated_cost_usd_cents"].as<std::int64_t>());
    item["actual_cost_usd_cents"] =
        row["actual_cost_usd_cents"].isNull()
            ? Json::Value::null
            : Json::Value(static_cast<Json::Int64>(
                  row["actual_cost_usd_cents"].as<std::int64_t>()));
    item["status"] = row["status"].as<std::string>();
    item["requested_by"] = row["requested_by_username"].as<std::string>();
    item["approved_by"] = nullable(row, "approved_by_username");
    item["receipt_reference"] = row["receipt_reference"].as<std::string>();
    item["cancel_reason"] = row["cancel_reason"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = nullable(row, "decided_at");
    item["ordered_at"] = nullable(row, "ordered_at");
    item["received_at"] = nullable(row, "received_at");
    return item;
}


Json::Value budgetJson(infrastructure::Transaction& transaction,
                       const std::string& organizationId)
{
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementCategories(transaction, organizationId);
    Json::Value items(Json::arrayValue);
    std::int64_t totalBudget = 0;
    std::int64_t totalCommitted = 0;
    std::int64_t totalSpent = 0;
    for (const auto& row : rows)
    {
        const auto budget = row["budget_usd_cents"].as<std::int64_t>();
        const auto committed = row["committed"].as<std::int64_t>();
        const auto spent = row["spent"].as<std::int64_t>();
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["budget_usd_cents"] = static_cast<Json::Int64>(budget);
        item["committed_usd_cents"] = static_cast<Json::Int64>(committed);
        item["spent_usd_cents"] = static_cast<Json::Int64>(spent);
        item["remaining_usd_cents"] =
            static_cast<Json::Int64>(budget - committed - spent);
        items.append(item);
        totalBudget += budget;
        totalCommitted += committed;
        totalSpent += spent;
    }
    Json::Value result;
    result["items"] = items;
    result["total_budget_usd_cents"] = static_cast<Json::Int64>(totalBudget);
    result["total_committed_usd_cents"] =
        static_cast<Json::Int64>(totalCommitted);
    result["total_spent_usd_cents"] = static_cast<Json::Int64>(totalSpent);
    result["total_remaining_usd_cents"] =
        static_cast<Json::Int64>(totalBudget - totalCommitted - totalSpent);
    return result;
}

std::int64_t categoryRemaining(infrastructure::Transaction& transaction,
                               const std::string& organizationId,
                               const std::string& category)
{
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementCategories2(transaction, organizationId, category);
    if (rows.empty())
        throw web::ApiError(404, "CATEGORY_NOT_FOUND",
                            "Procurement category not found");
    return rows[0]["remaining"].as<std::int64_t>();
}

Json::Value requestJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["estimated_cost_usd_cents"] =
        static_cast<Json::Int64>(row["estimated_cost_usd_cents"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = nullable(row, "decided_at");
    return item;
}

Json::Value shopItemJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["asset_id"] = row["asset_id"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["condition"] = row["condition"].as<std::string>();
    item["image_reference"] = row["image_reference"].as<std::string>();
    item["price_minor"] =
        static_cast<Json::Int64>(row["price_minor"].as<std::int64_t>());
    item["quantity_available"] = row["quantity_available"].as<int>();
    item["quantity_reserved"] = row["quantity_reserved"].as<int>();
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

Json::Value orderJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["item_id"] = row["item_id"].as<std::string>();
    item["item_title"] = row["item_title"].as<std::string>();
    item["buyer_member_id"] = row["buyer_member_id"].as<std::string>();
    item["buyer_username"] = row["buyer_username"].as<std::string>();
    item["quantity"] = row["quantity"].as<int>();
    item["unit_price_minor"] =
        static_cast<Json::Int64>(row["unit_price_minor"].as<std::int64_t>());
    item["total_minor"] =
        static_cast<Json::Int64>(row["total_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["delivery_note"] = row["delivery_note"].as<std::string>();
    item["dispute_reason"] = row["dispute_reason"].as<std::string>();
    item["resolution_note"] = row["resolution_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["delivered_at"] = nullable(row, "delivered_at");
    item["resolved_at"] = nullable(row, "resolved_at");
    return item;
}


std::int64_t lockTwoWallets(infrastructure::Transaction& transaction,
                            const std::string& organizationId,
                            const std::string& leftWallet,
                            const std::string& rightWallet,
                            const std::string& balanceWallet)
{
    const bool leftFirst = leftWallet < rightWallet;
    const std::int64_t leftBalance = lockedWalletBalance(
        transaction, organizationId, leftFirst ? leftWallet : rightWallet);
    const std::int64_t rightBalance = lockedWalletBalance(
        transaction, organizationId, leftFirst ? rightWallet : leftWallet);
    return balanceWallet == leftWallet ? leftBalance : rightBalance;
}

void deliverInventory(infrastructure::Transaction& transaction,
                      const std::string& organizationId,
                      const std::string& orderId)
{
    auto orders = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders(transaction, orderId, organizationId);
    if (orders.empty())
        throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
    if (orders[0]["status"].as<std::string>() == "DELIVERED")
        return;
    const std::string itemId = orders[0]["item_id"].as<std::string>();
    const std::string buyer = orders[0]["buyer"].as<std::string>();
    const int quantity = orders[0]["quantity"].as<int>();

    infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopItems(transaction, itemId, quantity);
    auto items = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopItems(transaction, itemId, organizationId);
    if (items.empty())
        throw web::ApiError(404, "SHOP_ITEM_NOT_FOUND", "Shop item not found");
    const std::string assetId = items[0]["asset_id"].as<std::string>();
    auto assets = infrastructure::repositories::TreasuryCommerceServiceRepository::selectAssets(transaction, assetId, organizationId);
    const int assetQuantity = assets.empty() ? 0 : assets[0]["quantity"].as<int>();
    if (assetQuantity <= quantity)
    {
        infrastructure::repositories::TreasuryCommerceServiceRepository::updateAssets(transaction, assetId, organizationId, buyer);
    }
    else
    {
        infrastructure::repositories::TreasuryCommerceServiceRepository::updateAssets2(transaction, assetId, organizationId, quantity);
    }
    infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders(transaction, orderId);
}

void refundOrder(infrastructure::Transaction& transaction,
                 const AuthContext& context,
                 const std::string& orderId,
                 const std::string& note)
{
    auto orders = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders2(transaction, orderId, context.member.organizationId);
    if (orders.empty())
        throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
    const std::string status = orders[0]["status"].as<std::string>();
    if (status == "CANCELLED")
        return;
    if (status == "DELIVERED")
        throw web::ApiError(409, "ORDER_ALREADY_DELIVERED",
                            "A delivered order cannot be refunded automatically");
    const std::string buyer = orders[0]["buyer"].as<std::string>();
    const std::int64_t total = orders[0]["total_minor"].as<std::int64_t>();
    const std::string treasuryWallet =
        systemWalletId(transaction, context.member.organizationId, "TREASURY");
    const std::string buyerWallet =
        memberWalletId(transaction, context.member.organizationId, buyer);
    const std::int64_t treasuryBalance = lockTwoWallets(
        transaction, context.member.organizationId,
        treasuryWallet, buyerWallet, treasuryWallet);
    if (treasuryBalance < total)
        throw web::ApiError(409, "INSUFFICIENT_TREASURY",
                            "The treasury cannot fund this refund");
    LedgerTransactionSpec spec;
    spec.organizationId = context.member.organizationId;
    spec.kind = "REFUND";
    spec.description = "Treasury Shop refund";
    spec.referenceType = "TREASURY_SHOP_ORDER";
    spec.referenceId = orderId;
    spec.createdBy = context.member.id;
    spec.postings = {{treasuryWallet, -total}, {buyerWallet, total}};
    const std::string transactionId = postLedgerTransaction(transaction, spec);

    infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopItems2(transaction, orders[0]["item_id"].as<std::string>(), orders[0]["quantity"].as<int>());
    infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders2(transaction, orderId, note, transactionId);
}

}  // namespace

Json::Value TreasuryCommerceService::budget(const AuthContext& context)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            return budgetJson(transaction, context.member.organizationId);
        });
}

Json::Value TreasuryCommerceService::listSuppliers(const AuthContext& context)
{
    requireTreasuryAdmin(context);
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementSuppliers(infrastructure::Database::client(), context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(supplierJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value TreasuryCommerceService::createSupplier(const AuthContext& context,
                                                    const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string name = web::requireString(body, "name", 200);
    const std::string contact = web::optionalString(body, "contact", "");
    const std::string notes = web::optionalString(body, "notes", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = infrastructure::repositories::TreasuryCommerceServiceRepository::insertProcurementSuppliers(transaction, context.member.organizationId, name, contact, notes, context.member.id);
            if (inserted.empty())
                throw web::ApiError(409, "SUPPLIER_EXISTS",
                                    "That supplier name already exists");
            Json::Value result;
            result["id"] = inserted[0]["id"].as<std::string>();
            result["name"] = name;
            result["contact"] = contact;
            result["notes"] = notes;
            result["active"] = true;
            result["created_at"] = inserted[0]["created_at"].as<std::string>();
            return result;
        });
}

Json::Value TreasuryCommerceService::listProcurement(const AuthContext& context,
                                                     const std::string& status,
                                                     int limit)
{
    requireTreasuryAdmin(context);
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query15(infrastructure::Database::client(), context.member.organizationId, status, std::max(1, std::min(limit, 200)));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(procurementJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value TreasuryCommerceService::createProcurement(
    const AuthContext& context, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string category =
        web::requireString(body, "category_code", 40);
    const std::string title = web::requireString(body, "title", 200);
    const std::string description = web::optionalString(body, "description", "");
    const std::string supplierId = web::optionalString(body, "supplier_id");
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    const std::int64_t estimated =
        web::requireInt64(body, "estimated_cost_usd_cents", 1);
    if (quantity > 100000 || estimated > 100000000)
        throw web::ApiError(422, "INVALID_FIELD", "quantity or cost is too large");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto categoryRow = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementCategories3(transaction, category);
            if (categoryRow.empty())
                throw web::ApiError(404, "CATEGORY_NOT_FOUND",
                                    "Procurement category not found");
            if (!supplierId.empty())
            {
                auto supplier = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementSuppliers2(transaction, supplierId, context.member.organizationId);
                if (supplier.empty())
                    throw web::ApiError(404, "SUPPLIER_NOT_FOUND",
                                        "Supplier not found");
            }
            auto inserted = infrastructure::repositories::TreasuryCommerceServiceRepository::insertProcurementProposals(transaction, context.member.organizationId, category, supplierId, title, description, static_cast<int>(quantity), std::to_string(estimated), context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "PROCUREMENT_FAILED",
                                    "Could not create the procurement proposal");
            const std::string id = inserted[0]["id"].as<std::string>();
            Json::Value payload;
            payload["procurement_id"] = id;
            payload["category_code"] = category;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PROCUREMENT_SUBMITTED",
                                             "procurement",
                                             id,
                                             payload);
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query19(transaction, id, context.member.organizationId);
            return procurementJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::procurementDetail(
    const AuthContext& context, const std::string& id)
{
    requireTreasuryAdmin(context);
    if (!std::regex_match(id, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid procurement id");
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query20(infrastructure::Database::client(), id, context.member.organizationId);
    if (rows.empty())
        throw web::ApiError(404, "PROCUREMENT_NOT_FOUND",
                            "Procurement proposal not found");
    return procurementJson(rows[0]);
}

Json::Value TreasuryCommerceService::approveProcurement(
    const AuthContext& context, const std::string& id, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string note = web::optionalString(body, "note", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementProposals(transaction, id, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "PROCUREMENT_NOT_FOUND",
                                    "Procurement proposal not found");
            if (rows[0]["status"].as<std::string>() != "SUBMITTED")
                throw web::ApiError(409, "PROCUREMENT_NOT_PENDING",
                                    "Only a submitted proposal can be approved");
            const auto estimated =
                rows[0]["estimated_cost_usd_cents"].as<std::int64_t>();
            const std::string categoryCode =
                rows[0]["category_code"].as<std::string>();
            infrastructure::repositories::TreasuryCommerceServiceRepository::lockProcurementCategory(transaction, categoryCode);
            if (categoryRemaining(transaction,
                                  context.member.organizationId,
                                  categoryCode) < estimated)
                throw web::ApiError(409, "BUDGET_EXCEEDED",
                                    "The category has insufficient remaining budget");
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateProcurementProposals(transaction, id, context.member.id);
            Json::Value payload;
            payload["procurement_id"] = id;
            if (!note.empty())
                payload["note"] = note;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PROCUREMENT_APPROVED",
                                             "procurement",
                                             id,
                                             payload);
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query23(transaction, id, context.member.organizationId);
            return procurementJson(updated[0]);
        });
}

Json::Value TreasuryCommerceService::markOrdered(const AuthContext& context,
                                                 const std::string& id)
{
    requireTreasuryAdminWithMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::updateProcurementProposals2(transaction, id, context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "PROCUREMENT_NOT_APPROVED",
                                    "Only an approved proposal can be ordered");
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query25(transaction, id, context.member.organizationId);
            return procurementJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::receiveProcurement(
    const AuthContext& context, const std::string& id, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::int64_t actual =
        web::requireInt64(body, "actual_cost_usd_cents", 0);
    const std::string receipt = web::requireString(body, "receipt_reference", 200);
    const bool createAsset = body.get("create_asset", true).asBool();
    const std::string location = web::optionalString(body, "location", "");
    const std::string custodian = web::optionalString(body, "custodian", "");
    const std::string condition =
        upperCopy(web::optionalString(body, "condition", "NEW"));

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementProposals2(transaction, id, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "PROCUREMENT_NOT_FOUND",
                                    "Procurement proposal not found");
            if (rows[0]["status"].as<std::string>() != "ORDERED")
                throw web::ApiError(409, "PROCUREMENT_NOT_ORDERED",
                                    "Only an ordered proposal can be received");
            const auto estimated =
                rows[0]["estimated_cost_usd_cents"].as<std::int64_t>();
            if (actual > estimated)
                throw web::ApiError(422, "COST_EXCEEDS_APPROVAL",
                                    "The actual cost exceeds the approved estimate");
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateProcurementProposals3(transaction, id, std::to_string(actual), receipt);
            std::string createdAssetId;
            if (createAsset)
            {
                auto asset = infrastructure::repositories::TreasuryCommerceServiceRepository::insertAssets(transaction, context.member.organizationId, rows[0]["title"].as<std::string>(), rows[0]["description"].as<std::string>(), rows[0]["category_code"].as<std::string>(), rows[0]["quantity"].as<int>(), condition, location, custodian, std::to_string(actual));
                if (!asset.empty())
                    createdAssetId = asset[0]["id"].as<std::string>();
            }
            Json::Value payload;
            payload["procurement_id"] = id;
            payload["actual_cost_usd_cents"] =
                static_cast<Json::Int64>(actual);
            payload["receipt_reference"] = receipt;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PROCUREMENT_RECEIVED",
                                             "procurement",
                                             id,
                                             payload);
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query29(transaction, id, context.member.organizationId);
            Json::Value result = procurementJson(updated[0]);
            result["created_asset_id"] =
                createdAssetId.empty() ? Json::Value::null
                                       : Json::Value(createdAssetId);
            return result;
        });
}

Json::Value TreasuryCommerceService::cancelProcurement(
    const AuthContext& context, const std::string& id, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string reason = web::requireString(body, "reason", 500);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::updateProcurementProposals4(transaction, id, context.member.organizationId, reason);
            if (updated.empty())
                throw web::ApiError(409, "PROCUREMENT_NOT_CANCELLABLE",
                                    "The procurement cannot be cancelled");
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query31(transaction, id, context.member.organizationId);
            return procurementJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::listRequests(const AuthContext& context,
                                                  const std::string& status,
                                                  int limit)
{
    const bool admin = treasuryAdmin(context);
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementRequests(infrastructure::Database::client(), context.member.organizationId, status, !admin, context.member.id, std::max(1, std::min(limit, 200)));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(requestJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = admin;
    return result;
}

Json::Value TreasuryCommerceService::createRequest(
    const AuthContext& context, const Json::Value& body)
{
    const std::string title = web::requireString(body, "title", 200);
    const std::string description = web::optionalString(body, "description", "");
    const std::int64_t estimated =
        web::optionalInt64(body, "estimated_cost_usd_cents", 0);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = infrastructure::repositories::TreasuryCommerceServiceRepository::insertProcurementRequests(transaction, context.member.organizationId, context.member.id, title, description, std::to_string(estimated));
            if (inserted.empty())
                throw web::ApiError(500, "REQUEST_FAILED",
                                    "Could not create the request");
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementRequests2(transaction, inserted[0]["id"].as<std::string>());
            return requestJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::decideRequest(
    const AuthContext& context, const std::string& id, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string decision =
        upperCopy(web::requireString(body, "status", 20));
    if (decision != "ACCEPTED" && decision != "DECLINED" &&
        decision != "PURCHASED")
        throw web::ApiError(400, "INVALID_FIELD", "invalid request status");
    const std::string note = web::optionalString(body, "note", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::updateProcurementRequests(transaction, id, decision, note, context.member.id, context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "REQUEST_NOT_OPEN",
                                    "Only an open request can be decided");
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectProcurementRequests3(transaction, id);
            return requestJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::listShopItems(const AuthContext& context)
{
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopItems2(infrastructure::Database::client(), context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(shopItemJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value TreasuryCommerceService::createShopItem(
    const AuthContext& context, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string assetId = web::requireString(body, "asset_id", 36);
    if (!std::regex_match(assetId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "asset_id must be a UUID");
    const std::string title = web::requireString(body, "title", 200);
    const std::string description = web::optionalString(body, "description", "");
    const std::string condition = web::optionalString(body, "condition", "");
    const std::string image = web::optionalString(body, "image_reference", "");
    const std::int64_t price = web::requireInt64(body, "price_minor", 1);
    if (price > kMaximumMinor)
        throw web::ApiError(422, "INVALID_FIELD",
                            "price_minor is outside the supported range");
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto assets = infrastructure::repositories::TreasuryCommerceServiceRepository::selectAssets2(transaction, assetId, context.member.organizationId);
            if (assets.empty())
                throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
            if (assets[0]["status"].as<std::string>() != "IN_INVENTORY")
                throw web::ApiError(422, "ASSET_NOT_AVAILABLE",
                                    "Only in-inventory assets can be listed");
            auto existing = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopItems3(transaction, assetId);
            if (!existing.empty())
                throw web::ApiError(409, "ASSET_ALREADY_LISTED",
                                    "The asset already has an active shop listing");
            if (quantity > assets[0]["quantity"].as<int>())
                throw web::ApiError(422, "INSUFFICIENT_INVENTORY",
                                    "The listing exceeds the available asset quantity");
            auto inserted = infrastructure::repositories::TreasuryCommerceServiceRepository::insertTreasuryShopItems(transaction, context.member.organizationId, assetId, title, description, condition, image, std::to_string(price), static_cast<int>(quantity), context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "SHOP_ITEM_FAILED",
                                    "Could not create the shop item");
            Json::Value payload;
            payload["shop_item_id"] = inserted[0]["id"].as<std::string>();
            payload["asset_id"] = assetId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "TREASURY_SHOP_ITEM_CREATED",
                                             "treasury_shop_item",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            Json::Value result;
            result["id"] = inserted[0]["id"].as<std::string>();
            result["asset_id"] = assetId;
            result["title"] = title;
            result["price_minor"] = static_cast<Json::Int64>(price);
            result["quantity_available"] = static_cast<Json::Int64>(quantity);
            result["quantity_reserved"] = 0;
            result["status"] = "ACTIVE";
            result["created_at"] = inserted[0]["created_at"].as<std::string>();
            return result;
        });
}

Json::Value TreasuryCommerceService::withdrawShopItem(
    const AuthContext& context, const std::string& id)
{
    requireTreasuryAdminWithMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopItems3(transaction, id, context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "SHOP_ITEM_NOT_WITHDRAWABLE",
                                    "The item has reservations or is not active");
            Json::Value result;
            result["id"] = id;
            result["status"] = "WITHDRAWN";
            return result;
        });
}

Json::Value TreasuryCommerceService::listOrders(const AuthContext& context,
                                                int limit)
{
    const bool admin = treasuryAdmin(context);
    auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query42(infrastructure::Database::client(), context.member.organizationId, !admin, context.member.id, std::max(1, std::min(limit, 200)));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(orderJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = admin;
    return result;
}

Json::Value TreasuryCommerceService::createOrder(
    const AuthContext& context, const std::string& itemId,
    const Json::Value& body, const std::string& idempotencyKey)
{
    if (!std::regex_match(itemId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid shop item id");
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "treasury_shop_order",
                idempotencyKey);
            if (existing)
            {
                auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query43(transaction, *existing, context.member.organizationId);
                if (rows.empty())
                    throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
                return orderJson(rows[0]);
            }
            auto items = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopItems4(transaction, itemId, context.member.organizationId);
            if (items.empty())
                throw web::ApiError(404, "SHOP_ITEM_NOT_FOUND", "Shop item not found");
            if (items[0]["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "SHOP_ITEM_WITHDRAWN",
                                    "The shop item is not available");
            const std::int64_t available =
                static_cast<std::int64_t>(
                    items[0]["quantity_available"].as<int>()) -
                static_cast<std::int64_t>(
                    items[0]["quantity_reserved"].as<int>());
            if (quantity > available)
                throw web::ApiError(409, "INSUFFICIENT_STOCK",
                                    "The requested quantity is not available");
            const std::int64_t unit = items[0]["price_minor"].as<std::int64_t>();
            if (unit <= 0 || unit > kMaximumMinor ||
                quantity > kMaximumMinor / unit)
                throw web::ApiError(422, "INVALID_FIELD",
                                    "order total is too large");
            const std::int64_t total = unit * quantity;
            const std::string buyerWallet = memberWalletId(
                transaction, context.member.organizationId, context.member.id);
            const std::string treasuryWallet = systemWalletId(
                transaction, context.member.organizationId, "TREASURY");
            if (lockTwoWallets(transaction,
                               context.member.organizationId,
                               buyerWallet,
                               treasuryWallet,
                               buyerWallet) < total)
                throw web::ApiError(409, "INSUFFICIENT_FUNDS",
                                    "The buyer does not have enough DC");
            auto inserted = infrastructure::repositories::TreasuryCommerceServiceRepository::insertTreasuryShopOrders(transaction, context.member.organizationId, itemId, context.member.id, static_cast<int>(quantity), std::to_string(unit), std::to_string(total));
            if (inserted.empty())
                throw web::ApiError(500, "ORDER_FAILED", "Could not create the order");
            const std::string orderId = inserted[0]["id"].as<std::string>();
            LedgerTransactionSpec spec;
            spec.organizationId = context.member.organizationId;
            spec.kind = "TRANSFER";
            spec.description = "Treasury Shop: " + items[0]["title"].as<std::string>();
            spec.referenceType = "TREASURY_SHOP_ORDER";
            spec.referenceId = orderId;
            spec.createdBy = context.member.id;
            spec.postings = {{buyerWallet, -total}, {treasuryWallet, total}};
            const std::string ledgerId = postLedgerTransaction(transaction, spec);
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders3(transaction, orderId, ledgerId);
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopItems4(transaction, itemId, static_cast<int>(quantity));
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "treasury_shop_order",
                                        idempotencyKey,
                                        orderId);
            Json::Value payload;
            payload["order_id"] = orderId;
            payload["total_minor"] = static_cast<Json::Int64>(total);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "TREASURY_SHOP_ORDER_PLACED",
                                             "treasury_shop_order",
                                             orderId,
                                             payload);
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::query48(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value TreasuryCommerceService::confirmDelivery(
    const AuthContext& context, const std::string& orderId, const Json::Value& body)
{
    const std::string note = web::optionalString(body, "delivery_note", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders3(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
            const bool buyer =
                rows[0]["buyer"].as<std::string>() == context.member.id;
            if (!buyer && !treasuryAdmin(context))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the buyer or a treasury administrator may confirm");
            if (!buyer)
                web::requireVerifiedMfa(context);
            if (rows[0]["status"].as<std::string>() != "RESERVED")
                throw web::ApiError(409, "ORDER_NOT_RESERVED",
                                    "Only a reserved order can be delivered");
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders4(transaction, orderId, note);
            deliverInventory(transaction,
                             context.member.organizationId,
                             orderId);
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query51(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value TreasuryCommerceService::cancelOrder(const AuthContext& context,
                                                 const std::string& orderId)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders4(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
            const bool buyer =
                rows[0]["buyer"].as<std::string>() == context.member.id;
            if (!buyer && !treasuryAdmin(context))
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the buyer or a treasury administrator may cancel");
            if (!buyer)
                web::requireVerifiedMfa(context);
            if (rows[0]["status"].as<std::string>() != "RESERVED")
                throw web::ApiError(409, "ORDER_NOT_CANCELLABLE",
                                    "Only a reserved order can be cancelled");
            refundOrder(transaction, context, orderId, "Cancelled before delivery");
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query53(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value TreasuryCommerceService::disputeOrder(
    const AuthContext& context, const std::string& orderId, const Json::Value& body)
{
    const std::string reason = web::requireString(body, "reason", 1000);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders5(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
            if (rows[0]["buyer"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the buyer may open a dispute");
            if (rows[0]["status"].as<std::string>() != "RESERVED")
                throw web::ApiError(409, "ORDER_NOT_DISPUTABLE",
                                    "Only a reserved order can be disputed");
            infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders5(transaction, orderId, reason);
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query56(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value TreasuryCommerceService::resolveDispute(
    const AuthContext& context, const std::string& orderId, const Json::Value& body)
{
    requireTreasuryAdminWithMfa(context);
    const std::string action = upperCopy(web::requireString(body, "action", 20));
    const std::string note = web::optionalString(body, "note", "");
    if (action != "REFUND" && action != "COMPLETE")
        throw web::ApiError(400, "INVALID_FIELD", "action must be REFUND or COMPLETE");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::TreasuryCommerceServiceRepository::selectTreasuryShopOrders5(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
            if (rows[0]["status"].as<std::string>() != "DISPUTED")
                throw web::ApiError(409, "ORDER_NOT_DISPUTED",
                                    "Only a disputed order can be resolved");
            if (rows[0]["buyer"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A buyer may not resolve their own dispute");
            if (action == "REFUND")
            {
                refundOrder(transaction, context, orderId,
                            note.empty() ? "Dispute refunded" : note);
            }
            else
            {
                deliverInventory(transaction,
                                 context.member.organizationId,
                                 orderId);
                const std::string resolution =
                    note.empty() ? std::string("Dispute resolved by delivery")
                                 : note;
                infrastructure::repositories::TreasuryCommerceServiceRepository::updateTreasuryShopOrders6(transaction, orderId, resolution);
            }
            auto updated = infrastructure::repositories::TreasuryCommerceServiceRepository::query59(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

}  // namespace dcms::application
