#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ExchangeServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT " + orderSelectColumns() + " FROM orders o " "JOIN markets m ON m.id = o.market_id " " AND m.organization_id = o.organization_id " "WHERE o.organization_id = $1 AND o.id = $2 AND o.member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarkets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, code, active FROM markets " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarkets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM markets WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, member_id::text, wallet_id::text, side, price, " "quantity, remaining, escrow_remaining, status FROM orders " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE orders SET remaining = $3, escrow_remaining = $4, " "status = $5, updated_at = now() " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO market_holdings " "(organization_id, market_id, member_id, quantity) " "VALUES ($1, $2, $3, $4) " "ON CONFLICT (market_id, member_id) DO UPDATE " "SET quantity = market_holdings.quantity + EXCLUDED.quantity";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT quantity FROM market_holdings " "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMarketHoldings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE market_holdings SET quantity = quantity - $4 " "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO orders " "(organization_id, market_id, member_id, wallet_id, side, price, " " quantity, remaining, escrow_remaining, status) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $7, $8, 'OPEN') " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertTrades(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO trades " "(organization_id, market_id, buy_order_id, sell_order_id, buyer_id, " " seller_id, price, quantity) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTrades(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.id::text AS id, m.code, m.title, m.category, m.unit, " "m.reference_usd_cents, m.active, " "(SELECT t.price FROM trades t " " WHERE t.organization_id = m.organization_id " " AND t.market_id = m.id " " ORDER BY t.created_at DESC, t.id DESC LIMIT 1) AS last_price, " "(SELECT MAX(o.price) FROM orders o " " WHERE o.organization_id = m.organization_id " " AND o.market_id = m.id AND o.side = 'BUY' " " AND o.status IN ('OPEN', 'PARTIAL') AND o.remaining > 0) AS best_bid, " "(SELECT MIN(o.price) FROM orders o " " WHERE o.organization_id = m.organization_id " " AND o.market_id = m.id AND o.side = 'SELL' " " AND o.status IN ('OPEN', 'PARTIAL') AND o.remaining > 0) AS best_ask, " "(SELECT COALESCE(SUM(t.quantity), 0)::bigint FROM trades t " " WHERE t.organization_id = m.organization_id " " AND t.market_id = m.id " " AND t.created_at >= now() - interval '24 hours') AS volume_24h " "FROM markets m WHERE m.organization_id = $1 " "ORDER BY m.active DESC, m.code ASC, m.id ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT price, SUM(remaining)::bigint AS quantity FROM orders " "WHERE organization_id = $1 AND market_id = $2 AND side = 'BUY' " "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 " "GROUP BY price ORDER BY price DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT price, SUM(remaining)::bigint AS quantity FROM orders " "WHERE organization_id = $1 AND market_id = $2 AND side = 'SELL' " "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 " "GROUP BY price ORDER BY price ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTrades2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT " "(SELECT t.price FROM trades t " " WHERE t.organization_id = $1 AND t.market_id = $2 " " ORDER BY t.created_at DESC, t.id DESC LIMIT 1) AS last_price, " "(SELECT ROUND(SUM(t.price::numeric * t.quantity) / " " NULLIF(SUM(t.quantity), 0))::bigint " " FROM trades t " " WHERE t.organization_id = $1 AND t.market_id = $2) AS vwap";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarketHoldings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT quantity FROM market_holdings " "WHERE organization_id = $1 AND market_id = $2 AND member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT market_id::text AS market_id FROM orders " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM members " "WHERE organization_id = $1 AND id = $2 " "AND username = '__treasury__' AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT m.reference_usd_cents, COALESCE(" " (SELECT round(dcpi_usd_cents_per_dc)::bigint " " FROM index_snapshots WHERE organization_id = $2 " " AND stale = false AND dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1), " " (SELECT opening_reference_usd_cents_per_dc " " FROM organization_settings WHERE organization_id = $2), " " 0) AS reference " "FROM markets m WHERE m.id = $1 AND m.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND username = '__treasury__' " "AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND username = '__treasury__' " "AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows lockRestingOrders(const Db& db,
                                                 bool incomingIsBuy,
                                                 Args&&... args)
    {
        const std::string direction = incomingIsBuy ? "ASC" : "DESC";
        const std::string sql =
            "SELECT id::text, member_id::text, wallet_id::text, side, price, "
            "quantity, remaining, escrow_remaining, status FROM orders "
            "WHERE organization_id = $1 AND market_id = $2 AND side = $3 "
            "AND status IN ('OPEN', 'PARTIAL') AND remaining > 0 "
            "ORDER BY price " +
            direction + ", created_at ASC, id ASC FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMarketTrades(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT t.id::text AS id, t.price, t.quantity, "
            "buyer.username AS buyer_username, "
            "seller.username AS seller_username, " +
            infrastructure::sqlUtc("t.created_at") +
            " AS created_at FROM trades t "
            "JOIN members buyer ON buyer.id = t.buyer_id "
            " AND buyer.organization_id = t.organization_id "
            "JOIN members seller ON seller.id = t.seller_id "
            " AND seller.organization_id = t.organization_id "
            "WHERE t.organization_id = $1 AND t.market_id = $2 "
            "ORDER BY t.created_at DESC, t.id DESC LIMIT $3::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT " + orderSelectColumns() +
            " FROM orders o "
            "JOIN markets m ON m.id = o.market_id "
            " AND m.organization_id = o.organization_id "
            "WHERE o.organization_id = $1 AND o.member_id = $2 "
            "ORDER BY o.created_at DESC, o.id DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTrade(const Db& db, Args&&... args)
    {
        static const std::string sql =
            "SELECT t.id::text AS id, t.market_id::text AS market_id, "
            "m.code AS market_code, m.title AS market_title, "
            "t.buy_order_id::text AS buy_order_id, "
            "t.sell_order_id::text AS sell_order_id, "
            "t.buyer_id::text AS buyer_id, t.seller_id::text AS seller_id, "
            "buyer.username AS buyer_username, "
            "seller.username AS seller_username, t.price, t.quantity, " +
            infrastructure::sqlUtc("t.created_at") +
            " AS created_at FROM trades t "
            "JOIN markets m ON m.id = t.market_id "
            " AND m.organization_id = t.organization_id "
            "JOIN members buyer ON buyer.id = t.buyer_id "
            " AND buyer.organization_id = t.organization_id "
            "JOIN members seller ON seller.id = t.seller_id "
            " AND seller.organization_id = t.organization_id "
            "WHERE t.organization_id = $1 AND t.id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string orderSelectColumns()
    {
        return "o.id::text AS id, o.market_id::text AS market_id, "
               "m.code AS market_code, m.title AS market_title, "
               "o.side, o.price, o.quantity, o.remaining, o.escrow_remaining, "
               "o.status, (o.quantity - o.remaining) AS filled_quantity, " +
               infrastructure::sqlUtc("o.created_at") + " AS created_at, " +
               infrastructure::sqlUtc("o.updated_at") + " AS updated_at";
    }

};

}  // namespace dcms::infrastructure::repositories
