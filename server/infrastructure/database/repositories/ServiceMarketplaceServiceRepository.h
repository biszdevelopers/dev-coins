#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ServiceMarketplaceServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectServiceOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT o.id::text AS id, o.organization_id::text AS organization_id, " "o.listing_id::text AS listing_id, " "o.buyer_member_id::text AS buyer_id, " "o.provider_member_id::text AS provider_id, o.amount_minor, " "o.escrow_id::text AS escrow_id, o.status, l.title " "FROM service_orders o JOIN service_listings l ON l.id = o.listing_id " "WHERE o.id = $1 AND o.organization_id = $2 FOR UPDATE OF o";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateEscrows(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE escrows SET status = $2, settled_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_orders SET status = $2, ledger_transaction_id = $3, " "completed_at = CASE WHEN $2 = 'COMPLETED' THEN now() ELSE completed_at END, " "resolved_at = CASE WHEN $2 = 'REFUNDED' THEN now() ELSE resolved_at END " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_listings SET status = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query5(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.organization_id = $1 AND " "(l.status = 'OPEN' OR l.provider_member_id = $2 OR $3::bool) " "ORDER BY l.status, l.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertServiceListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO service_listings " "(organization_id, provider_member_id, title, scope, deliverable, " " completion_conditions, price_minor, policy_attested) " "VALUES ($1, $2, $3, $4, $5, $6, $7, true) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query7(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceListings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_listings SET status = 'CANCELLED' " "WHERE id = $1 AND organization_id = $2 " "AND provider_member_id = $3 AND status = 'OPEN' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query9(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectServiceListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, provider_member_id::text AS provider_id, " "title, price_minor, status FROM service_listings " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertServiceOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO service_orders " "(organization_id, listing_id, buyer_member_id, " " provider_member_id, amount_minor) " "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertEscrows(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO escrows " "(organization_id, kind, buyer_id, seller_id, amount, status, " " reference_type, reference_id) " "VALUES ($1, 'SERVICE', $2, $3, $4, 'HELD', 'SERVICE_ORDER', $5) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_orders SET escrow_id = $2, " "ledger_transaction_id = $3 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceListings3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_listings SET status = 'ACCEPTED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query15(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query16(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.organization_id = $1 AND " "(o.buyer_member_id = $2 OR o.provider_member_id = $2 OR $3::bool) " "ORDER BY o.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_orders SET status = 'DELIVERED', " "delivered_at = now(), completion_note = $3 " "WHERE id = $1 AND organization_id = $2 " "AND provider_member_id = $4 AND status = 'HELD' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query18(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceOrders4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_orders SET status = 'DISPUTED', dispute_reason = $3 " "WHERE id = $1 AND organization_id = $2 " "AND (buyer_member_id = $4 OR provider_member_id = $4) " "AND status IN ('HELD','DELIVERED') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceListings4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_listings SET status = 'DISPUTED' " "WHERE id = (SELECT listing_id FROM service_orders WHERE id = $1)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query21(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateServiceOrders5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE service_orders SET resolution_note = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query23(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string listingSelect()
    {
        return "SELECT l.id::text AS id, l.title, l.scope, l.deliverable, "
               "l.completion_conditions, l.price_minor, l.status, "
               "m.username AS provider, l.provider_member_id::text AS provider_id, "
               "l.created_at::text AS created_at "
               "FROM service_listings l JOIN members m ON m.id = l.provider_member_id ";
    }

    static std::string orderSelect()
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

};

}  // namespace dcms::infrastructure::repositories
