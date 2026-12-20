#include "application/printing/PrintService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>
#include <string>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/PrintServiceRepository.h"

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

void requireTreasuryAdmin(const AuthContext& context)
{
    if (!treasuryAdmin(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A treasury administrator role is required");
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
}

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value parseObject(const std::string& text)
{
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        return Json::Value(Json::objectValue);
    return value;
}

Json::Value editionJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["card_definition_id"] = row["card_definition_id"].as<std::string>();
    item["card_code"] = row["card_code"].as<std::string>();
    item["card_name"] = row["card_name"].as<std::string>();
    item["card_rarity"] = row["card_rarity"].as<std::string>();
    item["code"] = row["code"].as<std::string>();
    item["name"] = row["name"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["price_minor"] =
        static_cast<Json::Int64>(row["price_minor"].as<std::int64_t>());
    item["quantity_limit"] = row["quantity_limit"].as<int>();
    item["design"] = parseObject(row["design"].as<std::string>());
    item["authorization_reference"] =
        row["authorization_reference"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}


Json::Value orderJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["edition_id"] = row["edition_id"].as<std::string>();
    item["edition_name"] = row["edition_name"].as<std::string>();
    item["card_name"] = row["card_name"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["quantity"] = row["quantity"].as<int>();
    item["unit_price_minor"] =
        static_cast<Json::Int64>(row["unit_price_minor"].as<std::int64_t>());
    item["total_minor"] =
        static_cast<Json::Int64>(row["total_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["delivery_address"] = row["delivery_address"].as<std::string>();
    item["batch_code"] = row["batch_code"].as<std::string>();
    item["carrier"] = row["carrier"].as<std::string>();
    item["tracking_number"] = row["tracking_number"].as<std::string>();
    item["external_order_reference"] =
        row["external_order_reference"].as<std::string>();
    item["shipped_at"] = nullable(row, "shipped_at");
    item["defect_note"] = row["defect_note"].as<std::string>();
    item["resolution_note"] = row["resolution_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["approved_at"] = nullable(row, "approved_at");
    item["produced_at"] = nullable(row, "produced_at");
    item["ready_at"] = nullable(row, "ready_at");
    item["delivered_at"] = nullable(row, "delivered_at");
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

void refundOrder(infrastructure::Transaction& transaction,
                 const AuthContext& context,
                 const std::string& orderId,
                 const std::string& note)
{
    auto orders = infrastructure::repositories::PrintServiceRepository::selectPrintOrders(transaction, orderId, context.member.organizationId);
    if (orders.empty())
        throw web::ApiError(404, "PRINT_ORDER_NOT_FOUND", "Print order not found");
    if (!orders[0]["refund_id"].isNull())
        return;
    const std::string memberId = orders[0]["member_id"].as<std::string>();
    const std::int64_t total = orders[0]["total_minor"].as<std::int64_t>();
    const std::string treasuryWallet = systemWalletId(
        transaction, context.member.organizationId, "TREASURY");
    const std::string memberWallet = memberWalletId(
        transaction, context.member.organizationId, memberId);
    if (lockTwoWallets(transaction,
                       context.member.organizationId,
                       treasuryWallet,
                       memberWallet,
                       treasuryWallet) < total)
        throw web::ApiError(409, "INSUFFICIENT_TREASURY",
                            "The treasury cannot fund this print refund");
    LedgerTransactionSpec spec;
    spec.organizationId = context.member.organizationId;
    spec.kind = "REFUND";
    spec.description = "Print order refund";
    spec.referenceType = "PRINT_ORDER";
    spec.referenceId = orderId;
    spec.createdBy = context.member.id;
    spec.postings = {{treasuryWallet, -total}, {memberWallet, total}};
    const std::string transactionId = postLedgerTransaction(transaction, spec);
    infrastructure::repositories::PrintServiceRepository::updatePrintOrders(transaction, orderId, note, transactionId);
}

std::string csvField(const std::string& raw)
{
    const bool neutralize =
        !raw.empty() &&
        (raw.front() == '=' || raw.front() == '+' || raw.front() == '-' ||
         raw.front() == '@' || raw.front() == '\t' || raw.front() == '\r');
    const std::string value = neutralize ? "'" + raw : raw;
    bool quoted = value.find_first_of(",\"\r\n") != std::string::npos;
    if (!quoted)
        return value;
    std::string escaped = "\"";
    for (char character : value)
    {
        if (character == '"')
            escaped += "\"\"";
        else
            escaped += character;
    }
    escaped += "\"";
    return escaped;
}

}  // namespace

Json::Value PrintService::listEditions(const AuthContext& context)
{
    const bool admin = treasuryAdmin(context);
    auto rows = infrastructure::repositories::PrintServiceRepository::query3(infrastructure::Database::client(), context.member.organizationId, admin);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(editionJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = admin;
    return result;
}

Json::Value PrintService::createEdition(const AuthContext& context,
                                        const Json::Value& body)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    const std::string cardId =
        web::requireString(body, "card_definition_id", 36);
    if (!std::regex_match(cardId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD",
                            "card_definition_id must be a UUID");
    const std::string code = web::requireString(body, "code", 80);
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string name = web::requireString(body, "name", 200);
    const std::int64_t price = web::requireInt64(body, "price_minor", 1);
    if (price > kMaximumMinor)
        throw web::ApiError(422, "INVALID_FIELD",
                            "price_minor is outside the supported range");
    const std::int64_t quantityLimit =
        web::optionalInt64(body, "quantity_limit", 20);
    if (quantityLimit < 1 || quantityLimit > 100)
        throw web::ApiError(422, "INVALID_FIELD",
                            "quantity_limit must be between 1 and 100");
    Json::Value design = body.isMember("design") && body["design"].isObject()
                             ? body["design"]
                             : Json::Value(Json::objectValue);
    if (!design.isMember("trimmed_mm"))
        design["trimmed_mm"] = "63x88";
    if (!design.isMember("bleed_mm"))
        design["bleed_mm"] = 3;
    if (!design.isMember("orientation"))
        design["orientation"] = "PORTRAIT";
    if (!design.isMember("raster_dpi"))
        design["raster_dpi"] = 300;
    if (design["trimmed_mm"].asString() != "63x88" ||
        design["bleed_mm"].asInt() != 3 ||
        design["orientation"].asString() != "PORTRAIT" ||
        design["raster_dpi"].asInt() < 300)
        throw web::ApiError(422, "INVALID_FIELD",
                            "Print design must use 63x88 mm, 3 mm bleed, portrait, "
                            "and at least 300 DPI");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto card = infrastructure::repositories::PrintServiceRepository::selectCardDefinitions(transaction, cardId);
            if (card.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card definition not found");
            if (!card[0]["print_eligible"].as<bool>())
                throw web::ApiError(422, "CARD_NOT_PRINTABLE",
                                    "This card is not eligible for printing");
            auto inserted = infrastructure::repositories::PrintServiceRepository::insertPrintEditions(transaction, context.member.organizationId, cardId, code, name, std::to_string(price), static_cast<int>(quantityLimit), jsonText(design), context.member.id);
            if (inserted.empty())
                throw web::ApiError(409, "PRINT_EDITION_EXISTS",
                                    "That print edition code already exists");
            const std::string id = inserted[0]["id"].as<std::string>();
            Json::Value payload;
            payload["edition_id"] = id;
            payload["code"] = code;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PRINT_EDITION_CREATED",
                                             "print_edition",
                                             id,
                                             payload);
            auto rows = infrastructure::repositories::PrintServiceRepository::query6(transaction, id, context.member.organizationId);
            return editionJson(rows[0]);
        });
}

Json::Value PrintService::setEditionStatus(const AuthContext& context,
                                           const std::string& id,
                                           const Json::Value& body)
{
    requireTreasuryAdmin(context);
    const std::string status =
        upperCopy(web::requireString(body, "status", 20));
    if (status != "ACTIVE" && status != "PAUSED" && status != "RETIRED")
        throw web::ApiError(400, "INVALID_FIELD", "invalid edition status");
    if (status == "ACTIVE")
        web::requireVerifiedMfa(context);
    const std::string authorization =
        web::optionalString(body, "authorization_reference", "");
    if (status == "ACTIVE" && authorization.size() < 3)
        throw web::ApiError(422, "AUTHORIZATION_REQUIRED",
                            "Record the production authorization reference");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::PrintServiceRepository::selectPrintEditions(transaction, id, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "PRINT_EDITION_NOT_FOUND",
                                    "Print edition not found");
            const std::string before = rows[0]["status"].as<std::string>();
            if (before == "RETIRED")
                throw web::ApiError(409, "PRINT_EDITION_RETIRED",
                                    "A retired edition cannot be reopened");
            if (status == "PAUSED" && before != "ACTIVE")
                throw web::ApiError(409, "INVALID_TRANSITION",
                                    "Only an active edition can be paused");
            if (status == "ACTIVE" && before != "DRAFT" && before != "PAUSED")
                throw web::ApiError(409, "INVALID_TRANSITION",
                                    "Only a draft or paused edition can be activated");
            infrastructure::repositories::PrintServiceRepository::updatePrintEditions(transaction, id, status, authorization);
            Json::Value payload;
            payload["edition_id"] = id;
            payload["before"] = before;
            payload["after"] = status;
            if (!authorization.empty())
                payload["authorization_reference"] = authorization;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PRINT_EDITION_STATUS_CHANGED",
                                             "print_edition",
                                             id,
                                             payload);
            auto updated = infrastructure::repositories::PrintServiceRepository::query9(transaction, id, context.member.organizationId);
            return editionJson(updated[0]);
        });
}

Json::Value PrintService::listOrders(const AuthContext& context, int limit)
{
    const bool admin = treasuryAdmin(context);
    auto rows = infrastructure::repositories::PrintServiceRepository::query10(infrastructure::Database::client(), context.member.organizationId, !admin, context.member.id, std::max(1, std::min(limit, 200)));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(orderJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = admin;
    return result;
}

Json::Value PrintService::createOrder(const AuthContext& context,
                                      const std::string& editionId,
                                      const Json::Value& body,
                                      const std::string& idempotencyKey)
{
    if (!std::regex_match(editionId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid edition id");
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    const std::string address = web::requireString(body, "delivery_address", 1000);
    if (address.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "A delivery address of at least 10 characters is required");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "print_order",
                idempotencyKey);
            if (existing)
            {
                auto rows = infrastructure::repositories::PrintServiceRepository::query11(transaction, *existing, context.member.organizationId);
                if (rows.empty())
                    throw web::ApiError(404, "PRINT_ORDER_NOT_FOUND",
                                        "Print order not found");
                return orderJson(rows[0]);
            }
            auto editions = infrastructure::repositories::PrintServiceRepository::selectPrintEditions2(transaction, editionId, context.member.organizationId);
            if (editions.empty())
                throw web::ApiError(404, "PRINT_EDITION_NOT_FOUND",
                                    "Print edition not found");
            if (editions[0]["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "PRINT_EDITION_UNAVAILABLE",
                                    "This print edition is not active");
            if (quantity > editions[0]["quantity_limit"].as<int>())
                throw web::ApiError(422, "QUANTITY_LIMIT_EXCEEDED",
                                    "The quantity exceeds this edition's limit");
            const std::int64_t unit = editions[0]["price_minor"].as<std::int64_t>();
            if (unit <= 0 || unit > kMaximumMinor ||
                quantity > kMaximumMinor / unit)
                throw web::ApiError(422, "INVALID_FIELD",
                                    "order total is too large");
            const std::int64_t total = unit * quantity;
            const std::string memberWallet = memberWalletId(
                transaction, context.member.organizationId, context.member.id);
            const std::string treasuryWallet = systemWalletId(
                transaction, context.member.organizationId, "TREASURY");
            if (lockTwoWallets(transaction,
                               context.member.organizationId,
                               memberWallet,
                               treasuryWallet,
                               memberWallet) < total)
                throw web::ApiError(409, "INSUFFICIENT_FUNDS",
                                    "The member does not have enough DC");
            auto inserted = infrastructure::repositories::PrintServiceRepository::insertPrintOrders(transaction, context.member.organizationId, editionId, context.member.id, static_cast<int>(quantity), std::to_string(unit), std::to_string(total), address);
            if (inserted.empty())
                throw web::ApiError(500, "PRINT_ORDER_FAILED",
                                    "Could not create the print order");
            const std::string orderId = inserted[0]["id"].as<std::string>();
            LedgerTransactionSpec spec;
            spec.organizationId = context.member.organizationId;
            spec.kind = "TRANSFER";
            spec.description = "Print order payment";
            spec.referenceType = "PRINT_ORDER";
            spec.referenceId = orderId;
            spec.createdBy = context.member.id;
            spec.postings = {{memberWallet, -total}, {treasuryWallet, total}};
            const std::string ledgerId = postLedgerTransaction(transaction, spec);
            infrastructure::repositories::PrintServiceRepository::updatePrintOrders2(transaction, orderId, ledgerId);
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "print_order",
                                        idempotencyKey,
                                        orderId);
            Json::Value payload;
            payload["order_id"] = orderId;
            payload["total_minor"] = static_cast<Json::Int64>(total);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PRINT_ORDER_SUBMITTED",
                                             "print_order",
                                             orderId,
                                             payload);
            auto rows = infrastructure::repositories::PrintServiceRepository::query15(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::approveOrder(const AuthContext& context,
                                       const std::string& orderId)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders3(transaction, orderId, context.member.organizationId, context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_SUBMITTED",
                                    "Only a submitted print order can be approved");
            auto rows = infrastructure::repositories::PrintServiceRepository::query17(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::startBatch(const AuthContext& context,
                                     const std::string& orderId,
                                     const Json::Value& body)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    const std::string batch = web::requireString(body, "batch_code", 80);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders4(transaction, orderId, context.member.organizationId, batch);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_APPROVED",
                                    "Only an approved order can enter production");
            auto rows = infrastructure::repositories::PrintServiceRepository::query19(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::markReady(const AuthContext& context,
                                    const std::string& orderId)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders5(transaction, orderId, context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_IN_PRODUCTION",
                                    "Only an in-production order can be marked ready");
            auto rows = infrastructure::repositories::PrintServiceRepository::query21(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::markDelivered(const AuthContext& context,
                                        const std::string& orderId,
                                        const Json::Value& body)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    const std::string note = web::optionalString(body, "note", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders6(transaction, orderId, context.member.organizationId, note);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_READY",
                                    "Only a ready order can be marked delivered");
            auto rows = infrastructure::repositories::PrintServiceRepository::query23(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::cancelOrder(const AuthContext& context,
                                      const std::string& orderId)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::PrintServiceRepository::selectPrintOrders2(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "PRINT_ORDER_NOT_FOUND",
                                    "Print order not found");
            const std::string status = rows[0]["status"].as<std::string>();
            const bool owner =
                rows[0]["member_id"].as<std::string>() == context.member.id;
            const bool admin = treasuryAdmin(context);
            if (!owner && !admin)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the buyer or treasury may cancel");
            if (admin && !(owner && status == "SUBMITTED"))
                web::requireVerifiedMfa(context);
            if (owner && !admin && status != "SUBMITTED")
                throw web::ApiError(409, "PRINT_ORDER_NOT_CANCELLABLE",
                                    "The buyer may cancel only a submitted order");
            if (status != "SUBMITTED" && status != "APPROVED")
                throw web::ApiError(409, "PRINT_ORDER_NOT_CANCELLABLE",
                                    "This print order cannot be cancelled");
            refundOrder(transaction, context, orderId, "Print order cancelled");
            auto updated = infrastructure::repositories::PrintServiceRepository::query25(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value PrintService::requestReprint(const AuthContext& context,
                                         const std::string& orderId,
                                         const Json::Value& body)
{
    const std::string note = web::requireString(body, "defect_note", 1000);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders7(transaction, orderId, context.member.organizationId, note, context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "REPRINT_NOT_AVAILABLE",
                                    "Only a delivered order can request a reprint");
            auto rows = infrastructure::repositories::PrintServiceRepository::query27(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::resolveDefect(const AuthContext& context,
                                        const std::string& orderId,
                                        const Json::Value& body)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    const std::string action = upperCopy(web::requireString(body, "action", 20));
    const std::string note = web::optionalString(body, "note", "");
    if (action != "REPRINT" && action != "REFUND")
        throw web::ApiError(400, "INVALID_FIELD", "action must be REPRINT or REFUND");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::PrintServiceRepository::selectPrintOrders3(transaction, orderId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "PRINT_ORDER_NOT_FOUND",
                                    "Print order not found");
            if (rows[0]["status"].as<std::string>() != "REPRINT_REQUESTED")
                throw web::ApiError(409, "REPRINT_NOT_REQUESTED",
                                    "No reprint is pending");
            if (action == "REFUND")
            {
                refundOrder(transaction, context, orderId,
                            note.empty() ? "Defective print refunded" : note);
            }
            else
            {
                const std::string resolution =
                    note.empty() ? std::string("Reprint authorized") : note;
                infrastructure::repositories::PrintServiceRepository::updatePrintOrders8(transaction, orderId, resolution);
            }
            auto updated = infrastructure::repositories::PrintServiceRepository::query30(transaction, orderId, context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value PrintService::setShipment(const AuthContext& context,
                                      const std::string& orderId,
                                      const Json::Value& body)
{
    requireTreasuryAdmin(context);
    web::requireVerifiedMfa(context);
    const std::string carrier = web::requireString(body, "carrier", 120);
    const std::string tracking =
        web::requireString(body, "tracking_number", 200);
    const std::string external =
        web::optionalString(body, "external_order_reference");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = infrastructure::repositories::PrintServiceRepository::updatePrintOrders9(transaction, orderId, context.member.organizationId, carrier, tracking, external);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_READY",
                                    "Only a ready or delivered order can carry shipment details");
            Json::Value payload;
            payload["order_id"] = orderId;
            payload["carrier"] = carrier;
            payload["tracking_number"] = tracking;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "PRINT_SHIPMENT_RECORDED",
                                             "print_order",
                                             orderId,
                                             payload);
            auto rows = infrastructure::repositories::PrintServiceRepository::query32(transaction, orderId, context.member.organizationId);
            return orderJson(rows[0]);
        });
}

PrintService::BatchExport PrintService::exportBatch(
    const AuthContext& context, const std::string& batchCode)
{
    requireTreasuryAdmin(context);
    if (batchCode.empty() || batchCode.size() > 80)
        throw web::ApiError(400, "INVALID_FIELD", "invalid batch code");
    auto rows = infrastructure::repositories::PrintServiceRepository::query33(infrastructure::Database::client(), context.member.organizationId, batchCode);
    if (rows.empty())
        throw web::ApiError(404, "BATCH_NOT_FOUND",
                            "No orders are recorded for this batch");
    std::ostringstream csv;
    csv << "order_id,edition,card,quantity,username,display_name,"
           "delivery_address,carrier,tracking_number,external_reference,status\r\n";
    for (const auto& row : rows)
    {
        csv << csvField(row["id"].as<std::string>()) << ','
            << csvField(row["edition_name"].as<std::string>()) << ','
            << csvField(row["card_name"].as<std::string>()) << ','
            << row["quantity"].as<int>() << ','
            << csvField(row["username"].as<std::string>()) << ','
            << csvField(row["display_name"].as<std::string>()) << ','
            << csvField(row["delivery_address"].as<std::string>()) << ','
            << csvField(row["carrier"].as<std::string>()) << ','
            << csvField(row["tracking_number"].as<std::string>()) << ','
            << csvField(row["external_order_reference"].as<std::string>()) << ','
            << csvField(row["status"].as<std::string>()) << "\r\n";
    }
    BatchExport result;
    result.filename = "print-batch-" + batchCode + ".csv";
    result.csv = csv.str();
    Json::Value payload;
    payload["batch_code"] = batchCode;
    payload["order_count"] = static_cast<Json::Int64>(rows.size());
    infrastructure::inTransaction([&](infrastructure::Transaction& transaction) {
        infrastructure::appendAuditEvent(transaction,
                                         context.member.organizationId,
                                         context.member.id,
                                         "PRINT_BATCH_EXPORTED",
                                         "print_batch",
                                         "",
                                         payload);
    });
    return result;
}

}  // namespace dcms::application
