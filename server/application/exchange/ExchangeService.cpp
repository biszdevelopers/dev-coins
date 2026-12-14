#include "application/exchange/ExchangeService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "domain/market/MatchingEngine.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

constexpr std::int64_t kMaximumOrderNotional = 9'000'000'000'000'000LL;
constexpr const char* kOrderIdempotencyScope = "order.create";

struct MarketState
{
    std::string id;
    std::string code;
    bool active{true};
};

struct BookOrder
{
    std::string id;
    std::string memberId;
    std::string walletId;
    std::string side;
    std::string status;
    std::int64_t price{0};
    std::int64_t quantity{0};
    std::int64_t remaining{0};
    std::int64_t escrowRemaining{0};
};

bool isUuid(const std::string& value)
{
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return true;
    if (value.size() != 36)
        return false;
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        const char character = value[index];
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (character != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(character)))
        {
            return false;
        }
    }
    return true;
}

void requireUuid(const std::string& value, const std::string& field)
{
    if (!isUuid(value))
        throw web::ApiError(400, "INVALID_FIELD",
                            field + " must be a UUID");
}

void requireOrderNotional(std::int64_t price, std::int64_t quantity)
{
    if (price <= 0 || quantity <= 0)
        throw web::ApiError(400, "INVALID_FIELD",
                            "price and quantity must be positive");
    if (price > kMaximumOrderNotional / quantity)
        throw web::ApiError(400, "INVALID_FIELD",
                            "price * quantity exceeds the supported maximum");
}

std::int64_t checkedAmount(std::int64_t price, std::int64_t quantity)
{
    if (price < 0 || quantity < 0)
        throw std::runtime_error("amount may not be negative");
    if (price == 0 || quantity == 0)
        return 0;
    if (price > std::numeric_limits<std::int64_t>::max() / quantity)
        throw std::runtime_error("amount overflow");
    return price * quantity;
}

std::string orderStatus(std::int64_t quantity, std::int64_t remaining)
{
    if (remaining == 0)
        return "FILLED";
    if (remaining < quantity)
        return "PARTIAL";
    return "OPEN";
}

Json::Value int64Json(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

Json::Value marketRowToJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["code"] = row["code"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["category"] = row["category"].as<std::string>();
    item["unit"] = row["unit"].as<std::string>();
    item["reference_usd_cents"] =
        int64Json(row["reference_usd_cents"].as<std::int64_t>());
    item["active"] = row["active"].as<bool>();
    item["last_price"] = row["last_price"].isNull()
        ? Json::Value()
        : int64Json(row["last_price"].as<std::int64_t>());
    item["best_bid"] = row["best_bid"].isNull()
        ? Json::Value()
        : int64Json(row["best_bid"].as<std::int64_t>());
    item["best_ask"] = row["best_ask"].isNull()
        ? Json::Value()
        : int64Json(row["best_ask"].as<std::int64_t>());
    item["volume_24h"] = int64Json(row["volume_24h"].as<std::int64_t>());
    return item;
}

Json::Value orderRowToJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["market_id"] = row["market_id"].as<std::string>();
    item["market_code"] = row["market_code"].as<std::string>();
    item["market_title"] = row["market_title"].as<std::string>();
    item["side"] = row["side"].as<std::string>();
    item["price"] = int64Json(row["price"].as<std::int64_t>());
    item["quantity"] = int64Json(row["quantity"].as<std::int64_t>());
    item["remaining"] = int64Json(row["remaining"].as<std::int64_t>());
    item["filled_quantity"] =
        int64Json(row["filled_quantity"].as<std::int64_t>());
    item["escrow_remaining"] =
        int64Json(row["escrow_remaining"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["updated_at"] = row["updated_at"].as<std::string>();
    return item;
}

Json::Value levelRowToJson(const drogon::orm::Row& row)
{
    Json::Value level;
    level["price"] = int64Json(row["price"].as<std::int64_t>());
    level["quantity"] = int64Json(row["quantity"].as<std::int64_t>());
    return level;
}

std::string orderSelectColumns()
{
    return "o.id::text AS id, o.market_id::text AS market_id, "
           "m.code AS market_code, m.title AS market_title, "
           "o.side, o.price, o.quantity, o.remaining, o.escrow_remaining, "
           "o.status, (o.quantity - o.remaining) AS filled_quantity, " +
           web::sqlUtc("o.created_at") + " AS created_at, " +
           web::sqlUtc("o.updated_at") + " AS updated_at";
}

Json::Value loadOrderJson(infrastructure::Transaction& transaction,
                          const std::string& organizationId,
                          const std::string& memberId,
                          const std::string& orderId)
{
    auto rows = transaction.execSqlSync(
        "SELECT " + orderSelectColumns() +
            " FROM orders o "
            "JOIN markets m ON m.id = o.market_id "
            " AND m.organization_id = o.organization_id "
            "WHERE o.organization_id = $1 AND o.id = $2 AND o.member_id = $3",
        organizationId,
        orderId,
        memberId);
    if (rows.empty())
        throw std::runtime_error("order could not be reloaded");
    return orderRowToJson(rows[0]);
}

MarketState lockMarket(infrastructure::Transaction& transaction,
                       const std::string& organizationId,
                       const std::string& marketId,
                       bool requireActive)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text, code, active FROM markets "
        "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        marketId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "MARKET_NOT_FOUND", "Market not found");

    MarketState market;
    market.id = rows[0]["id"].as<std::string>();
    market.code = rows[0]["code"].as<std::string>();
    market.active = rows[0]["active"].as<bool>();
    if (requireActive && !market.active)
        throw web::ApiError(409, "MARKET_INACTIVE",
                            "This market is not currently trading");
    return market;
}

void requireMarketExists(const std::string& organizationId,
                         const std::string& marketId)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT 1 FROM markets WHERE id = $1 AND organization_id = $2",
        marketId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "MARKET_NOT_FOUND", "Market not found");
}

BookOrder bookOrderFromRow(const drogon::orm::Row& row)
{
    BookOrder order;
    order.id = row["id"].as<std::string>();
    order.memberId = row["member_id"].as<std::string>();
    order.walletId = row["wallet_id"].as<std::string>();
    order.side = row["side"].as<std::string>();
    order.status = row["status"].as<std::string>();
    order.price = row["price"].as<std::int64_t>();
    order.quantity = row["quantity"].as<std::int64_t>();
    order.remaining = row["remaining"].as<std::int64_t>();
    order.escrowRemaining = row["escrow_remaining"].as<std::int64_t>();
    return order;
}

BookOrder lockOrder(infrastructure::Transaction& transaction,
                    const std::string& organizationId,
                    const std::string& orderId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text, member_id::text, wallet_id::text, side, price, "
        "quantity, remaining, escrow_remaining, status FROM orders "
        "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        orderId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "ORDER_NOT_FOUND", "Order not found");
    return bookOrderFromRow(rows[0]);
}

void updateOrder(infrastructure::Transaction& transaction,
                 const std::string& organizationId,
                 const BookOrder& order)
{
    auto updated = transaction.execSqlSync(
        "UPDATE orders SET remaining = $3, escrow_remaining = $4, "
        "status = $5, updated_at = now() "
        "WHERE id = $1 AND organization_id = $2",
        order.id,
        organizationId,
        order.remaining,
        order.escrowRemaining,
        order.status);
    if (updated.affectedRows() != std::size_t{1})
        throw std::runtime_error("order update did not affect one row");
}

void addHolding(infrastructure::Transaction& transaction,
                const std::string& organizationId,
                const std::string& marketId,
                const std::string& memberId,
                std::int64_t quantity)
{
    if (quantity <= 0)
        return;
    transaction.execSqlSync(
        "INSERT INTO market_holdings "
        "(organization_id, market_id, member_id, quantity) "
        "VALUES ($1, $2, $3, $4) "
        "ON CONFLICT (market_id, member_id) DO UPDATE "
        "SET quantity = market_holdings.quantity + EXCLUDED.quantity",
        organizationId,
        marketId,
        memberId,
        quantity);
}

void reserveHolding(infrastructure::Transaction& transaction,
                    const std::string& organizationId,
                    const std::string& marketId,
                    const std::string& memberId,
                    std::int64_t quantity)
{
    auto rows = transaction.execSqlSync(
        "SELECT quantity FROM market_holdings "
        "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3 "
        "FOR UPDATE",
        organizationId,
        marketId,
        memberId);
    const std::int64_t available =
        rows.empty() ? 0 : rows[0]["quantity"].as<std::int64_t>();
    if (available < quantity)
        throw web::ApiError(422, "INSUFFICIENT_HOLDINGS",
                            "You do not have enough units of this market");

    auto updated = transaction.execSqlSync(
        "UPDATE market_holdings SET quantity = quantity - $4 "
        "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3",
        organizationId,
        marketId,
        memberId,
        quantity);
    if (updated.affectedRows() != std::size_t{1})
        throw std::runtime_error("holding reservation did not affect one row");
}

std::string insertOrder(infrastructure::Transaction& transaction,
                        const std::string& organizationId,
                        const std::string& marketId,
                        const std::string& memberId,
                        const std::string& walletId,
                        const std::string& side,
                        std::int64_t price,
                        std::int64_t quantity,
                        std::int64_t escrowRemaining)
{
    auto inserted = transaction.execSqlSync(
        "INSERT INTO orders "
        "(organization_id, market_id, member_id, wallet_id, side, price, "
        " quantity, remaining, escrow_remaining, status) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $7, $8, 'OPEN') "
        "RETURNING id::text",
        organizationId,
        marketId,
        memberId,
        walletId,
        side,
        price,
        quantity,
        escrowRemaining);
    if (inserted.empty())
        throw std::runtime_error("order insert failed");
    return inserted[0]["id"].as<std::string>();
}

std::vector<BookOrder> lockRestingOrders(
    infrastructure::Transaction& transaction,
    const std::string& organizationId,
    const std::string& marketId,
    bool incomingIsBuy)
{
    const std::string side = incomingIsBuy ? "SELL" : "BUY";
    const std::string direction = incomingIsBuy ? "ASC" : "DESC";
    const std::string query =
        "SELECT id::text, member_id::text, wallet_id::text, side, price, "
        "quantity, remaining, escrow_remaining, status FROM orders "
        "WHERE organization_id = $1 AND market_id = $2 AND side = $3 "
        "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 "
        "ORDER BY price " +
        direction + ", created_at ASC, id ASC FOR UPDATE";

    auto rows = transaction.execSqlSync(query,
                                        organizationId,
                                        marketId,
                                        side);
    std::vector<BookOrder> orders;
    orders.reserve(rows.size());
    for (const auto& row : rows)
        orders.push_back(bookOrderFromRow(row));
    return orders;
}

void releaseFilledBuyEscrow(infrastructure::Transaction& transaction,
                            const std::string& organizationId,
                            const std::string& escrowWalletId,
                            const std::string& actorId,
                            BookOrder& order)
{
    if (order.remaining != 0 || order.escrowRemaining <= 0)
        return;

    const std::int64_t refund = order.escrowRemaining;
    postLedgerTransaction(
        transaction,
        {organizationId,
         "ESCROW_RELEASE",
         "Unused buy order escrow released",
         "order",
         order.id,
         actorId,
         {{escrowWalletId, -refund}, {order.walletId, refund}}});
    order.escrowRemaining = 0;
    updateOrder(transaction, organizationId, order);
}

void applyFill(infrastructure::Transaction& transaction,
               const std::string& organizationId,
               const MarketState& market,
               const std::string& escrowWalletId,
               const std::string& actorId,
               BookOrder& buyOrder,
               BookOrder& sellOrder,
               std::int64_t price,
               std::int64_t quantity)
{
    if (price <= 0 || quantity <= 0)
        throw std::runtime_error("invalid fill price or quantity");
    if (buyOrder.memberId == sellOrder.memberId)
        throw std::runtime_error("self trade is not allowed");
    if (buyOrder.remaining < quantity || sellOrder.remaining < quantity)
        throw std::runtime_error("fill exceeds an order's remaining quantity");

    const std::int64_t amount = checkedAmount(price, quantity);
    if (buyOrder.escrowRemaining < amount)
        throw std::runtime_error("buy order escrow does not cover the fill");

    auto trade = transaction.execSqlSync(
        "INSERT INTO trades "
        "(organization_id, market_id, buy_order_id, sell_order_id, buyer_id, "
        " seller_id, price, quantity) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) RETURNING id::text",
        organizationId,
        market.id,
        buyOrder.id,
        sellOrder.id,
        buyOrder.memberId,
        sellOrder.memberId,
        price,
        quantity);
    if (trade.empty())
        throw std::runtime_error("trade insert failed");
    const std::string tradeId = trade[0]["id"].as<std::string>();

    postLedgerTransaction(
        transaction,
        {organizationId,
         "TRADE",
         "Market trade " + market.code,
         "trade",
         tradeId,
         actorId,
         {{escrowWalletId, -amount}, {sellOrder.walletId, amount}}});

    buyOrder.remaining -= quantity;
    buyOrder.escrowRemaining -= amount;
    buyOrder.status = orderStatus(buyOrder.quantity, buyOrder.remaining);
    sellOrder.remaining -= quantity;
    sellOrder.status = orderStatus(sellOrder.quantity, sellOrder.remaining);
    updateOrder(transaction, organizationId, buyOrder);
    updateOrder(transaction, organizationId, sellOrder);
    addHolding(transaction,
               organizationId,
               market.id,
               buyOrder.memberId,
               quantity);
    releaseFilledBuyEscrow(transaction,
                           organizationId,
                           escrowWalletId,
                           actorId,
                           buyOrder);

    Json::Value payload;
    payload["trade_id"] = tradeId;
    payload["market_id"] = market.id;
    payload["buy_order_id"] = buyOrder.id;
    payload["sell_order_id"] = sellOrder.id;
    payload["buyer_id"] = buyOrder.memberId;
    payload["seller_id"] = sellOrder.memberId;
    payload["price"] = int64Json(price);
    payload["quantity"] = int64Json(quantity);
    infrastructure::appendAuditEvent(transaction,
                                     organizationId,
                                     actorId,
                                     "TRADE_EXECUTED",
                                     "trade",
                                     tradeId,
                                     payload);
}

void matchIncoming(infrastructure::Transaction& transaction,
                   const std::string& organizationId,
                   const MarketState& market,
                   const std::string& actorId,
                   BookOrder& incoming,
                   bool incomingIsBuy)
{
    auto resting = lockRestingOrders(transaction,
                                     organizationId,
                                     market.id,
                                     incomingIsBuy);

    std::vector<domain::RestingOrder> engineBook;
    engineBook.reserve(resting.size());
    std::map<std::string, std::size_t> positions;
    for (std::size_t position = 0; position < resting.size(); ++position)
    {
        engineBook.push_back({resting[position].id,
                              resting[position].memberId,
                              resting[position].price,
                              resting[position].remaining});
        positions[resting[position].id] = position;
    }

    const auto fills = domain::matchIncomingOrder(incomingIsBuy,
                                                  incoming.price,
                                                  incoming.remaining,
                                                  incoming.memberId,
                                                  engineBook);
    if (fills.empty())
        return;

    const std::string escrowWalletId =
        systemWalletId(transaction, organizationId, "ESCROW");
    for (const auto& fill : fills)
    {
        const auto position = positions.find(fill.restingOrderId);
        if (position == positions.end())
            throw std::runtime_error(
                "matching engine returned an unknown resting order");
        BookOrder& restingOrder = resting[position->second];
        if (incomingIsBuy)
            applyFill(transaction,
                      organizationId,
                      market,
                      escrowWalletId,
                      actorId,
                      incoming,
                      restingOrder,
                      fill.price,
                      fill.quantity);
        else
            applyFill(transaction,
                      organizationId,
                      market,
                      escrowWalletId,
                      actorId,
                      restingOrder,
                      incoming,
                      fill.price,
                      fill.quantity);
    }
}

Json::Value placeBuyOrder(infrastructure::Transaction& transaction,
                          const AuthContext& auth,
                          const MarketState& market,
                          std::int64_t price,
                          std::int64_t quantity)
{
    const std::string& organizationId = auth.member.organizationId;
    const std::string walletId =
        memberWalletId(transaction, organizationId, auth.member.id);
    const std::string escrowWalletId =
        systemWalletId(transaction, organizationId, "ESCROW");
    const std::int64_t amount = checkedAmount(price, quantity);
    const std::string orderId = insertOrder(transaction,
                                            organizationId,
                                            market.id,
                                            auth.member.id,
                                            walletId,
                                            "BUY",
                                            price,
                                            quantity,
                                            amount);
    postLedgerTransaction(
        transaction,
        {organizationId,
         "ESCROW_HOLD",
         "Buy order escrow",
         "order",
         orderId,
         auth.member.id,
         {{walletId, -amount}, {escrowWalletId, amount}}});

    BookOrder incoming;
    incoming.id = orderId;
    incoming.memberId = auth.member.id;
    incoming.walletId = walletId;
    incoming.side = "BUY";
    incoming.status = "OPEN";
    incoming.price = price;
    incoming.quantity = quantity;
    incoming.remaining = quantity;
    incoming.escrowRemaining = amount;
    matchIncoming(transaction,
                  organizationId,
                  market,
                  auth.member.id,
                  incoming,
                  true);
    return loadOrderJson(transaction,
                         organizationId,
                         auth.member.id,
                         orderId);
}

Json::Value placeSellOrder(infrastructure::Transaction& transaction,
                           const AuthContext& auth,
                           const MarketState& market,
                           std::int64_t price,
                           std::int64_t quantity)
{
    const std::string& organizationId = auth.member.organizationId;
    const std::string walletId =
        memberWalletId(transaction, organizationId, auth.member.id);
    reserveHolding(transaction,
                   organizationId,
                   market.id,
                   auth.member.id,
                   quantity);
    const std::string orderId = insertOrder(transaction,
                                            organizationId,
                                            market.id,
                                            auth.member.id,
                                            walletId,
                                            "SELL",
                                            price,
                                            quantity,
                                            0);

    BookOrder incoming;
    incoming.id = orderId;
    incoming.memberId = auth.member.id;
    incoming.walletId = walletId;
    incoming.side = "SELL";
    incoming.status = "OPEN";
    incoming.price = price;
    incoming.quantity = quantity;
    incoming.remaining = quantity;
    incoming.escrowRemaining = 0;
    matchIncoming(transaction,
                  organizationId,
                  market,
                  auth.member.id,
                  incoming,
                  false);
    return loadOrderJson(transaction,
                         organizationId,
                         auth.member.id,
                         orderId);
}

}  // namespace

Json::Value ExchangeService::listMarkets(const AuthContext& auth)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT m.id::text AS id, m.code, m.title, m.category, m.unit, "
        "m.reference_usd_cents, m.active, "
        "(SELECT t.price FROM trades t "
        " WHERE t.organization_id = m.organization_id "
        " AND t.market_id = m.id "
        " ORDER BY t.created_at DESC, t.id DESC LIMIT 1) AS last_price, "
        "(SELECT MAX(o.price) FROM orders o "
        " WHERE o.organization_id = m.organization_id "
        " AND o.market_id = m.id AND o.side = 'BUY' "
        " AND o.status IN ('OPEN', 'PARTIAL') AND o.remaining > 0) AS best_bid, "
        "(SELECT MIN(o.price) FROM orders o "
        " WHERE o.organization_id = m.organization_id "
        " AND o.market_id = m.id AND o.side = 'SELL' "
        " AND o.status IN ('OPEN', 'PARTIAL') AND o.remaining > 0) AS best_ask, "
        "(SELECT COALESCE(SUM(t.quantity), 0)::bigint FROM trades t "
        " WHERE t.organization_id = m.organization_id "
        " AND t.market_id = m.id "
        " AND t.created_at >= now() - interval '24 hours') AS volume_24h "
        "FROM markets m WHERE m.organization_id = $1 "
        "ORDER BY m.active DESC, m.code ASC, m.id ASC",
        auth.member.organizationId);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(marketRowToJson(row));

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ExchangeService::marketBook(const AuthContext& auth,
                                        const std::string& marketId)
{
    requireUuid(marketId, "id");
    const std::string& organizationId = auth.member.organizationId;
    requireMarketExists(organizationId, marketId);

    auto bids = infrastructure::Database::client().execSqlSync(
        "SELECT price, SUM(remaining)::bigint AS quantity FROM orders "
        "WHERE organization_id = $1 AND market_id = $2 AND side = 'BUY' "
        "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 "
        "GROUP BY price ORDER BY price DESC",
        organizationId,
        marketId);
    auto asks = infrastructure::Database::client().execSqlSync(
        "SELECT price, SUM(remaining)::bigint AS quantity FROM orders "
        "WHERE organization_id = $1 AND market_id = $2 AND side = 'SELL' "
        "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 "
        "GROUP BY price ORDER BY price ASC",
        organizationId,
        marketId);
    auto stats = infrastructure::Database::client().execSqlSync(
        "SELECT "
        "(SELECT t.price FROM trades t "
        " WHERE t.organization_id = $1 AND t.market_id = $2 "
        " ORDER BY t.created_at DESC, t.id DESC LIMIT 1) AS last_price, "
        "(SELECT ROUND(SUM(t.price::numeric * t.quantity) / "
        "              NULLIF(SUM(t.quantity), 0))::bigint "
        " FROM trades t "
        " WHERE t.organization_id = $1 AND t.market_id = $2) AS vwap",
        organizationId,
        marketId);

    Json::Value bidLevels(Json::arrayValue);
    for (const auto& row : bids)
        bidLevels.append(levelRowToJson(row));
    Json::Value askLevels(Json::arrayValue);
    for (const auto& row : asks)
        askLevels.append(levelRowToJson(row));

    Json::Value result;
    result["bids"] = bidLevels;
    result["asks"] = askLevels;
    if (stats.empty())
        throw std::runtime_error("market statistics query returned no row");
    result["last_price"] = stats[0]["last_price"].isNull()
        ? Json::Value()
        : int64Json(stats[0]["last_price"].as<std::int64_t>());
    result["vwap"] = stats[0]["vwap"].isNull()
        ? Json::Value()
        : int64Json(stats[0]["vwap"].as<std::int64_t>());
    return result;
}

Json::Value ExchangeService::marketTrades(const AuthContext& auth,
                                          const std::string& marketId,
                                          int limit)
{
    requireUuid(marketId, "id");
    const std::string& organizationId = auth.member.organizationId;
    requireMarketExists(organizationId, marketId);

    const int boundedLimit = limit < 1 ? 1 : (limit > 200 ? 200 : limit);
    const std::string query =
        "SELECT t.id::text AS id, t.price, t.quantity, "
        "buyer.username AS buyer_username, "
        "seller.username AS seller_username, " +
        web::sqlUtc("t.created_at") +
        " AS created_at FROM trades t "
        "JOIN members buyer ON buyer.id = t.buyer_id "
        " AND buyer.organization_id = t.organization_id "
        "JOIN members seller ON seller.id = t.seller_id "
        " AND seller.organization_id = t.organization_id "
        "WHERE t.organization_id = $1 AND t.market_id = $2 "
        "ORDER BY t.created_at DESC, t.id DESC LIMIT $3::int";

    auto rows = infrastructure::Database::client().execSqlSync(
        query,
        organizationId,
        marketId,
        boundedLimit);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["price"] = int64Json(row["price"].as<std::int64_t>());
        item["quantity"] = int64Json(row["quantity"].as<std::int64_t>());
        item["buyer_username"] = row["buyer_username"].as<std::string>();
        item["seller_username"] = row["seller_username"].as<std::string>();
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ExchangeService::marketHoldings(const AuthContext& auth,
                                            const std::string& marketId)
{
    requireUuid(marketId, "id");
    const std::string& organizationId = auth.member.organizationId;
    requireMarketExists(organizationId, marketId);

    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT quantity FROM market_holdings "
        "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3",
        organizationId,
        marketId,
        auth.member.id);

    Json::Value result;
    result["quantity"] = int64Json(
        rows.empty() ? 0 : rows[0]["quantity"].as<std::int64_t>());
    return result;
}

Json::Value ExchangeService::memberOrders(const AuthContext& auth)
{
    const std::string query =
        "SELECT " + orderSelectColumns() +
        " FROM orders o "
        "JOIN markets m ON m.id = o.market_id "
        " AND m.organization_id = o.organization_id "
        "WHERE o.organization_id = $1 AND o.member_id = $2 "
        "ORDER BY o.created_at DESC, o.id DESC";

    auto rows = infrastructure::Database::client().execSqlSync(
        query,
        auth.member.organizationId,
        auth.member.id);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(orderRowToJson(row));

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ExchangeService::placeOrder(const AuthContext& auth,
                                        const Json::Value& body,
                                        const std::string& idempotencyKey)
{
    const std::string marketId = web::requireString(body, "market_id", 36);
    requireUuid(marketId, "market_id");
    const std::string side = web::requireString(body, "side", 4);
    if (side != "BUY" && side != "SELL")
        throw web::ApiError(400, "INVALID_FIELD",
                            "side must be BUY or SELL");
    const std::string orderType = web::optionalString(body, "type", "LIMIT");
    if (orderType != "LIMIT")
        throw web::ApiError(400, "UNSUPPORTED_ORDER_TYPE",
                            "Only limit orders are supported");
    const std::int64_t price = web::requireInt64(body, "price", 1);
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    requireOrderNotional(price, quantity);

    const std::string& organizationId = auth.member.organizationId;
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const auto existing = beginIdempotentOperation(
                transaction,
                organizationId,
                auth.member.id,
                kOrderIdempotencyScope,
                idempotencyKey);
            if (existing)
                return loadOrderJson(transaction,
                                     organizationId,
                                     auth.member.id,
                                     *existing);

            const MarketState market =
                lockMarket(transaction, organizationId, marketId, true);
            Json::Value order = side == "BUY"
                ? placeBuyOrder(transaction, auth, market, price, quantity)
                : placeSellOrder(transaction, auth, market, price, quantity);
            completeIdempotentOperation(transaction,
                                        organizationId,
                                        auth.member.id,
                                        kOrderIdempotencyScope,
                                        idempotencyKey,
                                        order["id"].as<std::string>());
            return order;
        });
}

Json::Value ExchangeService::cancelOrder(const AuthContext& auth,
                                         const std::string& orderId)
{
    requireUuid(orderId, "id");
    const std::string& organizationId = auth.member.organizationId;
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto marketRows = transaction.execSqlSync(
                "SELECT market_id::text AS market_id FROM orders "
                "WHERE id = $1 AND organization_id = $2",
                orderId,
                organizationId);
            if (marketRows.empty())
                throw web::ApiError(404, "ORDER_NOT_FOUND",
                                    "Order not found");
            const std::string marketId =
                marketRows[0]["market_id"].as<std::string>();
            lockMarket(transaction, organizationId, marketId, false);
            BookOrder order =
                lockOrder(transaction, organizationId, orderId);

            if (order.memberId != auth.member.id)
            {
                const bool mayManageTreasury =
                    auth.member.hasRole("MARKET_ADMIN") ||
                    auth.member.hasRole("DMC_MEMBER") ||
                    auth.member.hasRole("ADMIN");
                bool treasuryOrder = false;
                if (mayManageTreasury)
                {
                    auto treasuryRows = transaction.execSqlSync(
                        "SELECT 1 FROM members "
                        "WHERE organization_id = $1 AND id = $2 "
                        "AND username = '__treasury__' AND is_system = true",
                        organizationId,
                        order.memberId);
                    treasuryOrder = !treasuryRows.empty();
                }
                if (!treasuryOrder)
                    throw web::ApiError(403, "FORBIDDEN",
                                        "You may only cancel your own orders");
                web::requireVerifiedMfa(auth);
            }
            if (order.status != "OPEN" && order.status != "PARTIAL")
                throw web::ApiError(
                    409,
                    "ORDER_NOT_CANCELLABLE",
                    "Only open or partially filled orders can be cancelled");

            std::int64_t refunded = 0;
            std::int64_t releasedHoldings = 0;
            if (order.side == "BUY" && order.escrowRemaining > 0)
            {
                const std::string escrowWalletId =
                    systemWalletId(transaction, organizationId, "ESCROW");
                postLedgerTransaction(
                    transaction,
                    {organizationId,
                     "REFUND",
                     "Cancelled buy order escrow refund",
                     "order",
                     order.id,
                     auth.member.id,
                     {{escrowWalletId, -order.escrowRemaining},
                      {order.walletId, order.escrowRemaining}}});
                refunded = order.escrowRemaining;
                order.escrowRemaining = 0;
            }
            else if (order.side == "SELL" && order.remaining > 0)
            {
                addHolding(transaction,
                           organizationId,
                           marketId,
                           order.memberId,
                           order.remaining);
                releasedHoldings = order.remaining;
            }

            order.status = "CANCELLED";
            updateOrder(transaction, organizationId, order);

            Json::Value payload;
            payload["order_id"] = order.id;
            payload["market_id"] = marketId;
            payload["side"] = order.side;
            payload["price"] = int64Json(order.price);
            payload["quantity"] = int64Json(order.quantity);
            payload["remaining"] = int64Json(order.remaining);
            payload["escrow_refunded"] = int64Json(refunded);
            payload["holdings_released"] = int64Json(releasedHoldings);
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             auth.member.id,
                                             "ORDER_CANCELLED",
                                             "order",
                                             order.id,
                                             payload);
            return loadOrderJson(transaction,
                                 organizationId,
                                 order.memberId,
                                 order.id);
        });
}

Json::Value ExchangeService::placeTreasuryOrder(const AuthContext& auth,
                                                const std::string& marketId,
                                                const Json::Value& body,
                                                const std::string& idempotencyKey)
{
    web::requireRole(auth, "DMC_MEMBER");
    web::requireVerifiedMfa(auth);
    requireUuid(marketId, "id");
    const std::string side = web::optionalString(body, "side", "SELL");
    if (side != "SELL")
        throw web::ApiError(400, "INVALID_SIDE",
                            "Treasury orders may only be SELL orders");
    const std::int64_t price = web::requireInt64(body, "price", 1);
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    requireOrderNotional(price, quantity);

    const std::string& organizationId = auth.member.organizationId;
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const MarketState market =
                lockMarket(transaction, organizationId, marketId, true);
            auto referenceRows = transaction.execSqlSync(
                "SELECT m.reference_usd_cents, COALESCE("
                "  (SELECT round(dcpi_usd_cents_per_dc)::bigint "
                "     FROM index_snapshots WHERE organization_id = $2 "
                "      AND stale = false AND dcpi_usd_cents_per_dc IS NOT NULL "
                "     ORDER BY computed_at DESC LIMIT 1), "
                "  (SELECT opening_reference_usd_cents_per_dc "
                "     FROM organization_settings WHERE organization_id = $2), "
                "  0) AS reference "
                "FROM markets m WHERE m.id = $1 AND m.organization_id = $2",
                marketId,
                organizationId);
            if (referenceRows.empty())
                throw web::ApiError(404, "MARKET_NOT_FOUND", "Market not found");
            const std::int64_t marketReference =
                referenceRows[0]["reference_usd_cents"].as<std::int64_t>();
            const std::int64_t reference =
                referenceRows[0]["reference"].as<std::int64_t>();
            if (reference <= 0)
                throw web::ApiError(
                    422,
                    "REFERENCE_PRICE_UNAVAILABLE",
                    "No verified index snapshot or DMC opening reference is available");
            const std::int64_t minimumPrice =
                std::max<std::int64_t>(1,
                                       (marketReference * 100 + reference - 1) /
                                           reference);
            if (price < minimumPrice)
                throw web::ApiError(
                    422,
                    "PRICE_BELOW_REFERENCE",
                    "Treasury sell price is below the recorded market reference");
            auto treasuryRows = transaction.execSqlSync(
                "SELECT id::text AS id FROM members "
                "WHERE organization_id = $1 AND username = '__treasury__' "
                "AND is_system = true",
                organizationId);
            if (treasuryRows.empty())
                throw web::ApiError(409, "TREASURY_NOT_CONFIGURED",
                                    "The treasury member is not configured");
            const std::string treasuryMemberId =
                treasuryRows[0]["id"].as<std::string>();
            const std::string treasuryWalletId =
                systemWalletId(transaction, organizationId, "TREASURY");
            const auto existing = beginIdempotentOperation(
                transaction,
                organizationId,
                auth.member.id,
                "treasury.order",
                idempotencyKey);
            if (existing)
            {
                Json::Value replay = loadOrderJson(transaction,
                                                   organizationId,
                                                   treasuryMemberId,
                                                   *existing);
                replay["idempotent_replay"] = true;
                return replay;
            }
            reserveHolding(transaction,
                           organizationId,
                           market.id,
                           treasuryMemberId,
                           quantity);
            const std::string orderId = insertOrder(transaction,
                                                    organizationId,
                                                    market.id,
                                                    treasuryMemberId,
                                                    treasuryWalletId,
                                                    "SELL",
                                                    price,
                                                    quantity,
                                                    0);

            BookOrder incoming;
            incoming.id = orderId;
            incoming.memberId = treasuryMemberId;
            incoming.walletId = treasuryWalletId;
            incoming.side = "SELL";
            incoming.status = "OPEN";
            incoming.price = price;
            incoming.quantity = quantity;
            incoming.remaining = quantity;
            incoming.escrowRemaining = 0;
            matchIncoming(transaction,
                          organizationId,
                          market,
                          auth.member.id,
                          incoming,
                          false);

            completeIdempotentOperation(transaction,
                                        organizationId,
                                        auth.member.id,
                                        "treasury.order",
                                        idempotencyKey,
                                        orderId);

            Json::Value payload;
            payload["order_id"] = orderId;
            payload["market_id"] = market.id;
            payload["side"] = "SELL";
            payload["price"] = int64Json(price);
            payload["quantity"] = int64Json(quantity);
            payload["treasury_member_id"] = treasuryMemberId;
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             auth.member.id,
                                             "TREASURY_ORDER_PLACED",
                                             "order",
                                             orderId,
                                             payload);
            return loadOrderJson(transaction,
                                 organizationId,
                                 treasuryMemberId,
                                 orderId);
        });
}

Json::Value ExchangeService::allocateHoldings(const AuthContext& auth,
                                              const std::string& marketId,
                                              const Json::Value& body,
                                              const std::string& idempotencyKey)
{
    web::requireRole(auth, "DMC_MEMBER");
    web::requireVerifiedMfa(auth);
    requireUuid(marketId, "id");
    const std::string memberUsername =
        web::requireString(body, "member_username", 200);
    const std::int64_t quantity = web::requireInt64(body, "quantity", 1);
    if (quantity > kMaximumOrderNotional)
        throw web::ApiError(400, "INVALID_FIELD",
                            "quantity exceeds the supported maximum");

    const std::string& organizationId = auth.member.organizationId;
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            const MarketState market =
                lockMarket(transaction, organizationId, marketId, false);
            auto memberRows = transaction.execSqlSync(
                "SELECT id::text AS id, status FROM members "
                "WHERE organization_id = $1 AND lower(username) = lower($2)",
                organizationId,
                memberUsername);
            if (memberRows.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND",
                                    "Member not found");
            const std::string memberId =
                memberRows[0]["id"].as<std::string>();
            if (memberId == auth.member.id)
                throw web::ApiError(
                    403,
                    "SELF_ALLOCATION_FORBIDDEN",
                    "A DMC member may not allocate treasury holdings to themselves");
            const std::string status =
                memberRows[0]["status"].as<std::string>();
            if (status != "ACTIVE")
                throw web::ApiError(422, "MEMBER_NOT_ACTIVE",
                                    "Allocations require an active member");

            auto treasuryRows = transaction.execSqlSync(
                "SELECT id::text AS id FROM members "
                "WHERE organization_id = $1 AND username = '__treasury__' "
                "AND is_system = true",
                organizationId);
            if (treasuryRows.empty())
                throw web::ApiError(409, "TREASURY_NOT_CONFIGURED",
                                    "The treasury member is not configured");
            const std::string treasuryMemberId =
                treasuryRows[0]["id"].as<std::string>();

            const auto existing = beginIdempotentOperation(
                transaction,
                organizationId,
                auth.member.id,
                "market.allocation",
                idempotencyKey);
            if (existing)
            {
                Json::Value replay;
                replay["idempotent_replay"] = true;
                replay["market_id"] = market.id;
                replay["member_id"] = memberId;
                replay["member_username"] = memberUsername;
                return replay;
            }

            reserveHolding(transaction,
                           organizationId,
                           market.id,
                           treasuryMemberId,
                           quantity);
            addHolding(transaction,
                       organizationId,
                       market.id,
                       memberId,
                       quantity);

            Json::Value payload;
            payload["market_id"] = market.id;
            payload["from_member_id"] = treasuryMemberId;
            payload["to_member_id"] = memberId;
            payload["to_member_username"] = memberUsername;
            payload["quantity"] = int64Json(quantity);
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             auth.member.id,
                                             "MARKET_ALLOCATION",
                                             "market",
                                             market.id,
                                             payload);

            completeIdempotentOperation(transaction,
                                        organizationId,
                                        auth.member.id,
                                        "market.allocation",
                                        idempotencyKey,
                                        market.id);

            Json::Value result;
            result["market_id"] = market.id;
            result["member_id"] = memberId;
            result["member_username"] = memberUsername;
            result["quantity"] = int64Json(quantity);
            return result;
        });
}

Json::Value ExchangeService::tradeDetail(const AuthContext& auth,
                                         const std::string& tradeId)
{
    requireUuid(tradeId, "id");
    const std::string& organizationId = auth.member.organizationId;
    const std::string query =
        "SELECT t.id::text AS id, t.market_id::text AS market_id, "
        "m.code AS market_code, m.title AS market_title, "
        "t.buy_order_id::text AS buy_order_id, "
        "t.sell_order_id::text AS sell_order_id, "
        "t.buyer_id::text AS buyer_id, t.seller_id::text AS seller_id, "
        "buyer.username AS buyer_username, "
        "seller.username AS seller_username, t.price, t.quantity, " +
        web::sqlUtc("t.created_at") +
        " AS created_at FROM trades t "
        "JOIN markets m ON m.id = t.market_id "
        " AND m.organization_id = t.organization_id "
        "JOIN members buyer ON buyer.id = t.buyer_id "
        " AND buyer.organization_id = t.organization_id "
        "JOIN members seller ON seller.id = t.seller_id "
        " AND seller.organization_id = t.organization_id "
        "WHERE t.organization_id = $1 AND t.id = $2";

    auto rows = infrastructure::Database::client().execSqlSync(
        query,
        organizationId,
        tradeId);
    if (rows.empty())
        throw web::ApiError(404, "TRADE_NOT_FOUND", "Trade not found");

    const drogon::orm::Row& row = rows[0];
    const std::string buyerId = row["buyer_id"].as<std::string>();
    const std::string sellerId = row["seller_id"].as<std::string>();
    const bool participant =
        auth.member.id == buyerId || auth.member.id == sellerId;
    const bool privileged = auth.member.hasRole("ADMIN") ||
                            auth.member.hasRole("DMC_MEMBER") ||
                            auth.member.hasRole("EVALUATOR") ||
                            auth.member.hasRole("AUDITOR");
    if (!participant && !privileged)
        throw web::ApiError(403, "FORBIDDEN",
                            "You may only view your own trades");

    Json::Value result;
    result["id"] = row["id"].as<std::string>();
    result["market_id"] = row["market_id"].as<std::string>();
    result["market_code"] = row["market_code"].as<std::string>();
    result["market_title"] = row["market_title"].as<std::string>();
    result["buy_order_id"] = row["buy_order_id"].as<std::string>();
    result["sell_order_id"] = row["sell_order_id"].as<std::string>();
    result["buyer_username"] = row["buyer_username"].as<std::string>();
    result["seller_username"] = row["seller_username"].as<std::string>();
    result["price"] = int64Json(row["price"].as<std::int64_t>());
    result["quantity"] = int64Json(row["quantity"].as<std::int64_t>());
    result["created_at"] = row["created_at"].as<std::string>();
    return result;
}

}  // namespace dcms::application
