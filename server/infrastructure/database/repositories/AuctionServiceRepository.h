#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AuctionServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectIndexSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(" " (SELECT round(dcpi_usd_cents_per_dc)::bigint " " FROM index_snapshots " " WHERE organization_id = $1 AND stale = false " " AND dcpi_usd_cents_per_dc IS NOT NULL " " ORDER BY computed_at DESC LIMIT 1), " " (SELECT opening_reference_usd_cents_per_dc " " FROM organization_settings WHERE organization_id = $1), 0" ") AS reference";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, asset_id::text, " "COALESCE(seller_member_id::text, '') AS seller_member_id, " "created_by::text AS creator_id, " "COALESCE(winner_member_id::text, '') AS winner_member_id, " "COALESCE(winning_escrow_id::text, '') AS winning_escrow_id, " "COALESCE(winning_bid, 0) AS winning_bid, " "reserve_price, min_increment, status, " "(ends_at > now()) AS accepting_bids, " "(now() >= ends_at) AS ended, " + infrastructure::sqlUtc("ends_at") + " AS ends_at FROM auctions " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctionBids(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, bidder_id::text, escrow_id::text, amount " "FROM auction_bids WHERE auction_id = $1 AND organization_id = $2 " "AND status = 'ACTIVE' ORDER BY amount DESC, created_at ASC " "LIMIT 1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectEscrows(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, buyer_id::text, " "COALESCE(seller_id::text, '') AS seller_id, amount, status " "FROM escrows WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM wallets " "WHERE organization_id = $1 AND owner_member_id = $2 AND kind = 'MEMBER'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM members " "WHERE organization_id = $1 AND username = '__treasury__' " "AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEscrows(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE escrows SET status = 'RELEASED', settled_at = now() " "WHERE id = $1 AND organization_id = $2 AND status = 'HELD'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEscrows2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE escrows SET status = 'REFUNDED', settled_at = now() " "WHERE id = $1 AND organization_id = $2 AND status = 'HELD'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT count(*)::bigint AS total FROM auctions " "WHERE organization_id = $1 AND ($2 = '' OR status = $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query10(const Db& db, Args&&... args)
    {
        static const std::string sql =  auctionSelectSql() + "WHERE a.organization_id = $1 AND ($2 = '' OR a.status = $2) " "ORDER BY a.ends_at ASC, a.created_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query11(const Db& db, Args&&... args)
    {
        static const std::string sql =  auctionSelectSql() + "WHERE a.id = $1 AND a.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, name, description, category, condition_grade, quantity, " "ownership_status, status, fair_market_value_usd_cents, " "liquidation_value_usd_cents FROM assets " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctionBids2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT b.id::text, b.bidder_id::text, COALESCE(m.username, '') " " AS bidder_username, b.amount, b.status, " + infrastructure::sqlUtc("b.created_at") + " AS created_at FROM auction_bids b " "LEFT JOIN members m ON m.id = b.bidder_id " "WHERE b.auction_id = $1 AND b.organization_id = $2 " "ORDER BY b.amount DESC, b.created_at ASC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query14(const Db& db, Args&&... args)
    {
        static const std::string sql =  auctionSelectSql() + "WHERE a.id = $1 AND a.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT ownership_status, status, quantity, " " liquidation_value_usd_cents, fair_market_value_usd_cents " "FROM assets " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM members " "WHERE organization_id = $1 AND username = '__treasury__' " "AND is_system = true";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM auctions " "WHERE organization_id = $1 AND asset_id = $2 " "AND status IN ('OPEN', 'PENDING_RECEIPT') LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery18(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT ($1::timestamptz > now() + interval '5 minutes') " " AS acceptable";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO auctions " "(organization_id, asset_id, seller_member_id, reserve_price, " " min_increment, starts_at, ends_at, status, created_by) " "VALUES ($1, $2, $3, $4, $5, now(), $6::timestamptz, 'OPEN', $7) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET status = 'AUCTIONED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query21(const Db& db, Args&&... args)
    {
        static const std::string sql =  auctionSelectSql() + "WHERE a.id = $1 AND a.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctionBids3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT b.id::text, b.bidder_id::text, b.escrow_id::text, " "b.amount, b.status, " + infrastructure::sqlUtc("b.created_at") + " AS created_at, " "(SELECT COALESCE(max(amount), 0) FROM auction_bids " " WHERE auction_id = b.auction_id " " AND organization_id = b.organization_id) AS highest_bid " "FROM auction_bids b WHERE b.id = $1 AND b.organization_id = $2 " "AND b.auction_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT is_system, username FROM members " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctionBids(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auction_bids SET status = 'OUTBID' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertEscrows(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO escrows " "(organization_id, kind, buyer_id, seller_id, amount, status, " " reference_type, reference_id) " "VALUES ($1, 'AUCTION', $2, NULL, $3, 'HELD', 'auction', $4) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuctionBids(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO auction_bids " "(organization_id, auction_id, bidder_id, amount, status, escrow_id) " "VALUES ($1, $2, $3, $4, 'ACTIVE', $5) " "RETURNING id::text, " + infrastructure::sqlUtc("created_at") + " AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auctions SET status = 'FAILED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET status = 'IN_INVENTORY', " "ownership_status = 'CLUB', owner_member_id = NULL " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auctions SET status = 'PENDING_RECEIPT', " "winner_member_id = $3, winning_bid = $4, winning_escrow_id = $5 " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctionBids2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auction_bids SET status = 'WINNING' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET ownership_status = 'PENDING_TRANSFER' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuctions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, " "created_by::text AS created_by " "FROM auctions WHERE status = 'OPEN' AND ends_at <= now() " "ORDER BY ends_at ASC LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDisputeCases(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM dispute_cases " "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' " "LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET owner_member_id = $3, " "ownership_status = 'MEMBER', status = 'MEMBER_OWNED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auctions SET status = 'COMPLETED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctionBids3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auction_bids SET status = 'WINNING' " "WHERE auction_id = $1 AND organization_id = $2 " "AND status IN ('ACTIVE', 'WINNING')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertInventoryMovements(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO inventory_movements " "(organization_id, asset_id, from_owner_member_id, " " to_owner_member_id, movement_type, notes) " "VALUES ($1, $2, $3, $4, 'AUCTION_SALE', $5)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDisputeCases2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM dispute_cases " "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDisputeCases(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO dispute_cases " "(organization_id, escrow_id, opened_by, reason, status) " "VALUES ($1, $2, $3, $4, 'OPEN') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDisputeCases3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM dispute_cases " "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET status = 'IN_INVENTORY', " "ownership_status = 'CLUB', owner_member_id = NULL " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auctions SET status = 'FAILED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctionBids4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auction_bids SET status = 'REFUNDED' " "WHERE auction_id = $1 AND organization_id = $2 " "AND status = 'WINNING'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET owner_member_id = $3, " "ownership_status = 'MEMBER', status = 'MEMBER_OWNED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auctions SET status = 'COMPLETED' " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuctionBids5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE auction_bids SET status = 'WINNING' " "WHERE auction_id = $1 AND organization_id = $2 " "AND status = 'WINNING'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertInventoryMovements2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO inventory_movements " "(organization_id, asset_id, from_owner_member_id, " " to_owner_member_id, movement_type, notes) " "VALUES ($1, $2, $3, $4, 'AUCTION_SALE', $5)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateDisputeCases(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE dispute_cases SET status = $3, resolution = $4, " "resolved_by = $5, resolved_at = now() " "WHERE id = $1 AND organization_id = $2 AND status = 'OPEN'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string auctionSelectSql()
    {
        return "SELECT a.id::text, a.asset_id::text, ast.name AS asset_name, "
               "ast.category AS asset_category, a.reserve_price, a.min_increment, " +
               infrastructure::sqlUtc("a.starts_at") +
               " AS starts_at, " + infrastructure::sqlUtc("a.ends_at") +
               " AS ends_at, a.status, COALESCE(w.username, '') AS winner_username, "
               "a.winning_bid, "
               "(SELECT count(*)::bigint FROM auction_bids b "
               " WHERE b.auction_id = a.id AND b.organization_id = a.organization_id) "
               "  AS bid_count, "
               "COALESCE((SELECT max(b.amount) FROM auction_bids b "
               " WHERE b.auction_id = a.id AND b.organization_id = a.organization_id), 0) "
               "  AS highest_bid, " +
               infrastructure::sqlUtc("a.created_at") +
               " AS created_at "
               "FROM auctions a "
               "JOIN assets ast ON ast.id = a.asset_id "
               "LEFT JOIN members w ON w.id = a.winner_member_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
