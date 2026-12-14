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

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");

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

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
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

Json::Value editionJson(const drogon::orm::Row& row)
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

std::string editionSelect()
{
    return "SELECT e.id::text AS id, e.card_definition_id::text AS card_definition_id, "
           "d.code AS card_code, d.name AS card_name, d.rarity AS card_rarity, "
           "e.code, e.name, e.status, e.price_minor, e.quantity_limit, "
           "e.design::text AS design, e.authorization_reference, "
           "e.created_at::text AS created_at "
           "FROM print_editions e JOIN card_definitions d ON d.id = e.card_definition_id ";
}

Json::Value orderJson(const drogon::orm::Row& row)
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

std::string orderSelect()
{
    return "SELECT o.id::text AS id, o.edition_id::text AS edition_id, "
           "e.name AS edition_name, d.name AS card_name, "
           "o.member_id::text AS member_id, m.username, m.display_name, o.quantity, "
           "o.unit_price_minor, o.total_minor, o.status, o.delivery_address, "
           "o.batch_code, o.carrier, o.tracking_number, "
           "o.external_order_reference, o.defect_note, o.resolution_note, "
           "o.created_at::text AS created_at, o.approved_at::text AS approved_at, "
           "o.produced_at::text AS produced_at, o.ready_at::text AS ready_at, "
           "o.shipped_at::text AS shipped_at, "
           "o.delivered_at::text AS delivered_at "
           "FROM print_orders o JOIN print_editions e ON e.id = o.edition_id "
           "JOIN card_definitions d ON d.id = e.card_definition_id "
           "JOIN members m ON m.id = o.member_id ";
}

void refundOrder(infrastructure::Transaction& transaction,
                 const AuthContext& context,
                 const std::string& orderId,
                 const std::string& note)
{
    auto orders = transaction.execSqlSync(
        "SELECT buyer.member_id::text AS member_id, buyer.total_minor, "
        "buyer.status, buyer.refund_transaction_id::text AS refund_id "
        "FROM print_orders buyer WHERE buyer.id = $1 AND buyer.organization_id = $2 "
        "FOR UPDATE",
        orderId,
        context.member.organizationId);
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
    if (lockedWalletBalance(transaction,
                            context.member.organizationId,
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
    transaction.execSqlSync(
        "UPDATE print_orders SET status = 'REFUNDED', resolution_note = $2, "
        "refund_transaction_id = $3, resolved_at = now() WHERE id = $1",
        orderId,
        note,
        transactionId);
}

std::string csvField(const std::string& value)
{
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
    auto rows = infrastructure::Database::client().execSqlSync(
        editionSelect() +
            "WHERE e.organization_id = $1 AND ($2::bool OR e.status = 'ACTIVE') "
            "ORDER BY e.status, e.name",
        context.member.organizationId,
        admin);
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
            auto card = transaction.execSqlSync(
                "SELECT id::text AS id, print_eligible FROM card_definitions "
                "WHERE id = $1",
                cardId);
            if (card.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card definition not found");
            if (!card[0]["print_eligible"].as<bool>())
                throw web::ApiError(422, "CARD_NOT_PRINTABLE",
                                    "This card is not eligible for printing");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO print_editions "
                "(organization_id, card_definition_id, code, name, price_minor, "
                " quantity_limit, design, created_by) "
                "VALUES ($1, $2, $3, $4, $5::bigint, $6, $7::jsonb, $8) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                cardId,
                code,
                name,
                std::to_string(price),
                static_cast<int>(quantityLimit),
                jsonText(design),
                context.member.id);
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
            auto rows = transaction.execSqlSync(
                editionSelect() + "WHERE e.id = $1 AND e.organization_id = $2",
                id,
                context.member.organizationId);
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
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, status FROM print_editions "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                id,
                context.member.organizationId);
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
            transaction.execSqlSync(
                "UPDATE print_editions SET status = $2, "
                "authorization_reference = CASE WHEN $3 = '' "
                "  THEN authorization_reference ELSE $3 END WHERE id = $1",
                id,
                status,
                authorization);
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
            auto updated = transaction.execSqlSync(
                editionSelect() + "WHERE e.id = $1 AND e.organization_id = $2",
                id,
                context.member.organizationId);
            return editionJson(updated[0]);
        });
}

Json::Value PrintService::listOrders(const AuthContext& context, int limit)
{
    const bool admin = treasuryAdmin(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        orderSelect() +
            "WHERE o.organization_id = $1 AND (NOT $2::bool OR "
            "o.member_id = $3) ORDER BY o.created_at DESC LIMIT $4::int",
        context.member.organizationId,
        !admin,
        context.member.id,
        std::max(1, std::min(limit, 200)));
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
                auto rows = transaction.execSqlSync(
                    orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                    *existing,
                    context.member.organizationId);
                if (rows.empty())
                    throw web::ApiError(404, "PRINT_ORDER_NOT_FOUND",
                                        "Print order not found");
                return orderJson(rows[0]);
            }
            auto editions = transaction.execSqlSync(
                "SELECT id::text AS id, price_minor, quantity_limit, status "
                "FROM print_editions WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                editionId,
                context.member.organizationId);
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
            const std::int64_t total = unit * quantity;
            const std::string memberWallet = memberWalletId(
                transaction, context.member.organizationId, context.member.id);
            const std::string treasuryWallet = systemWalletId(
                transaction, context.member.organizationId, "TREASURY");
            if (lockedWalletBalance(transaction,
                                    context.member.organizationId,
                                    memberWallet) < total)
                throw web::ApiError(409, "INSUFFICIENT_FUNDS",
                                    "The member does not have enough DC");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO print_orders "
                "(organization_id, edition_id, member_id, quantity, "
                " unit_price_minor, total_minor, delivery_address) "
                "VALUES ($1, $2, $3, $4, $5::bigint, $6::bigint, $7) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                editionId,
                context.member.id,
                static_cast<int>(quantity),
                std::to_string(unit),
                std::to_string(total),
                address);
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
            transaction.execSqlSync(
                "UPDATE print_orders SET ledger_transaction_id = $2 WHERE id = $1",
                orderId,
                ledgerId);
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
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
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
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET status = 'APPROVED', approved_by = $3, "
                "approved_at = now() WHERE id = $1 AND organization_id = $2 "
                "AND status = 'SUBMITTED' RETURNING id::text",
                orderId,
                context.member.organizationId,
                context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_SUBMITTED",
                                    "Only a submitted print order can be approved");
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::startBatch(const AuthContext& context,
                                     const std::string& orderId,
                                     const Json::Value& body)
{
    requireTreasuryAdmin(context);
    const std::string batch = web::requireString(body, "batch_code", 80);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET status = 'IN_PRODUCTION', batch_code = $3, "
                "produced_at = now() WHERE id = $1 AND organization_id = $2 "
                "AND status = 'APPROVED' RETURNING id::text",
                orderId,
                context.member.organizationId,
                batch);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_APPROVED",
                                    "Only an approved order can enter production");
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::markReady(const AuthContext& context,
                                    const std::string& orderId)
{
    requireTreasuryAdmin(context);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET status = 'READY', ready_at = now() "
                "WHERE id = $1 AND organization_id = $2 AND status = 'IN_PRODUCTION' "
                "RETURNING id::text",
                orderId,
                context.member.organizationId);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_IN_PRODUCTION",
                                    "Only an in-production order can be marked ready");
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::markDelivered(const AuthContext& context,
                                        const std::string& orderId,
                                        const Json::Value& body)
{
    requireTreasuryAdmin(context);
    const std::string note = web::optionalString(body, "note", "");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET status = 'DELIVERED', delivered_at = now(), "
                "resolution_note = CASE WHEN $3 = '' THEN resolution_note ELSE $3 END "
                "WHERE id = $1 AND organization_id = $2 AND status = 'READY' "
                "RETURNING id::text",
                orderId,
                context.member.organizationId,
                note);
            if (updated.empty())
                throw web::ApiError(409, "PRINT_ORDER_NOT_READY",
                                    "Only a ready order can be marked delivered");
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::cancelOrder(const AuthContext& context,
                                      const std::string& orderId)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT member_id::text AS member_id, status FROM print_orders "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                orderId,
                context.member.organizationId);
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
            if (owner && !admin && status != "SUBMITTED")
                throw web::ApiError(409, "PRINT_ORDER_NOT_CANCELLABLE",
                                    "The buyer may cancel only a submitted order");
            if (status != "SUBMITTED" && status != "APPROVED")
                throw web::ApiError(409, "PRINT_ORDER_NOT_CANCELLABLE",
                                    "This print order cannot be cancelled");
            refundOrder(transaction, context, orderId, "Print order cancelled");
            auto updated = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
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
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET status = 'REPRINT_REQUESTED', "
                "defect_note = $3 WHERE id = $1 AND organization_id = $2 "
                "AND member_id = $4 AND status = 'DELIVERED' RETURNING id::text",
                orderId,
                context.member.organizationId,
                note,
                context.member.id);
            if (updated.empty())
                throw web::ApiError(409, "REPRINT_NOT_AVAILABLE",
                                    "Only a delivered order can request a reprint");
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

Json::Value PrintService::resolveDefect(const AuthContext& context,
                                        const std::string& orderId,
                                        const Json::Value& body)
{
    requireTreasuryAdmin(context);
    const std::string action = upperCopy(web::requireString(body, "action", 20));
    const std::string note = web::optionalString(body, "note", "");
    if (action != "REPRINT" && action != "REFUND")
        throw web::ApiError(400, "INVALID_FIELD", "action must be REPRINT or REFUND");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT status FROM print_orders WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                orderId,
                context.member.organizationId);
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
                transaction.execSqlSync(
                    "UPDATE print_orders SET status = 'APPROVED', batch_code = '', "
                    "produced_at = NULL, ready_at = NULL, delivered_at = NULL, "
                    "resolution_note = $2 WHERE id = $1",
                    orderId,
                    resolution);
            }
            auto updated = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(updated[0]);
        });
}

Json::Value PrintService::setShipment(const AuthContext& context,
                                      const std::string& orderId,
                                      const Json::Value& body)
{
    requireTreasuryAdmin(context);
    const std::string carrier = web::requireString(body, "carrier", 120);
    const std::string tracking =
        web::requireString(body, "tracking_number", 200);
    const std::string external =
        web::optionalString(body, "external_order_reference");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto updated = transaction.execSqlSync(
                "UPDATE print_orders SET carrier = $3, tracking_number = $4, "
                "external_order_reference = $5, shipped_at = COALESCE(shipped_at, now()) "
                "WHERE id = $1 AND organization_id = $2 "
                "AND status IN ('READY','DELIVERED') RETURNING id::text",
                orderId,
                context.member.organizationId,
                carrier,
                tracking,
                external);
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
            auto rows = transaction.execSqlSync(
                orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2",
                orderId,
                context.member.organizationId);
            return orderJson(rows[0]);
        });
}

PrintService::BatchExport PrintService::exportBatch(
    const AuthContext& context, const std::string& batchCode)
{
    requireTreasuryAdmin(context);
    if (batchCode.empty() || batchCode.size() > 80)
        throw web::ApiError(400, "INVALID_FIELD", "invalid batch code");
    auto rows = infrastructure::Database::client().execSqlSync(
        orderSelect() +
            "WHERE o.organization_id = $1 AND o.batch_code = $2 "
            "AND o.status NOT IN ('CANCELLED','REFUNDED') "
            "ORDER BY o.created_at, o.id",
        context.member.organizationId,
        batchCode);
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
