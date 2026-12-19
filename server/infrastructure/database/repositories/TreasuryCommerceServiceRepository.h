#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class TreasuryCommerceServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementCategories(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.code, c.name, c.budget_usd_cents, " "COALESCE(SUM(CASE WHEN p.status IN ('APPROVED','ORDERED') " "THEN p.estimated_cost_usd_cents END), 0) AS committed, " "COALESCE(SUM(CASE WHEN p.status = 'RECEIVED' " "THEN COALESCE(p.actual_cost_usd_cents, p.estimated_cost_usd_cents) END), 0) AS spent " "FROM procurement_categories c " "LEFT JOIN procurement_proposals p ON p.category_code = c.code " " AND p.organization_id = $1 " "GROUP BY c.code, c.name, c.budget_usd_cents " "ORDER BY c.code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementCategories2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.budget_usd_cents - " "COALESCE(SUM(CASE WHEN p.status IN ('APPROVED','ORDERED') " "THEN p.estimated_cost_usd_cents END), 0) - " "COALESCE(SUM(CASE WHEN p.status = 'RECEIVED' " "THEN COALESCE(p.actual_cost_usd_cents, p.estimated_cost_usd_cents) END), 0) " "AS remaining " "FROM procurement_categories c " "LEFT JOIN procurement_proposals p ON p.category_code = c.code " " AND p.organization_id = $1 " "WHERE c.code = $2 " "GROUP BY c.code, c.budget_usd_cents";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT item_id::text AS item_id, buyer_member_id::text AS buyer, quantity, status " "FROM treasury_shop_orders WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_items SET quantity_available = quantity_available - $2, " "quantity_reserved = GREATEST(0, quantity_reserved - $2) WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT asset_id::text AS asset_id FROM treasury_shop_items " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT quantity FROM assets WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET quantity = 0, status = 'MEMBER_OWNED', " "ownership_status = 'MEMBER', owner_member_id = $3 WHERE id = $1 " "AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE assets SET quantity = quantity - $3 WHERE id = $1 " "AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET status = 'DELIVERED', " "delivered_at = COALESCE(delivered_at, now()) WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT item_id::text AS item_id, buyer_member_id::text AS buyer, " "quantity, total_minor, status " "FROM treasury_shop_orders WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopItems2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_items SET quantity_reserved = " "GREATEST(0, quantity_reserved - $2) WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET status = 'CANCELLED', " "resolution_note = $2, refund_transaction_id = $3, resolved_at = now() " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementSuppliers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, name, contact, notes, active, " "created_at::text AS created_at FROM procurement_suppliers " "WHERE organization_id = $1 ORDER BY active DESC, name";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertProcurementSuppliers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO procurement_suppliers " "(organization_id, name, contact, notes, created_by) " "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id, " "created_at::text AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query15(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.organization_id = $1 AND ($2 = '' OR p.status = $2) " "ORDER BY p.created_at DESC LIMIT $3::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows lockProcurementCategory(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT code FROM procurement_categories WHERE code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementCategories3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT code FROM procurement_categories WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementSuppliers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM procurement_suppliers WHERE id = $1 " "AND organization_id = $2 AND active";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertProcurementProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO procurement_proposals " "(organization_id, category_code, supplier_id, title, description, " " quantity, estimated_cost_usd_cents, requested_by) " "VALUES ($1, $2, NULLIF($3, '')::uuid, $4, $5, $6, $7::bigint, $8) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query19(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query20(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, category_code, estimated_cost_usd_cents, status " "FROM procurement_proposals WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateProcurementProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE procurement_proposals SET status = 'APPROVED', " "approved_by = $2, decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query23(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateProcurementProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE procurement_proposals SET status = 'ORDERED', " "ordered_at = now() WHERE id = $1 AND organization_id = $2 " "AND status = 'APPROVED' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query25(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementProposals2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, category_code, title, description, quantity, " "estimated_cost_usd_cents, status " "FROM procurement_proposals WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateProcurementProposals3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE procurement_proposals SET status = 'RECEIVED', " "actual_cost_usd_cents = $2::bigint, receipt_reference = $3, " "received_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAssets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO assets " "(organization_id, name, description, category, quantity, " " condition_grade, location, custodian, acquisition_cost_usd_cents, " " fair_market_value_usd_cents, status, simulated) " "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9::bigint, $9::bigint, " " 'IN_INVENTORY', false) RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query29(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateProcurementProposals4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE procurement_proposals SET status = 'CANCELLED', " "cancel_reason = $3, decided_at = COALESCE(decided_at, now()) " "WHERE id = $1 AND organization_id = $2 " "AND status IN ('SUBMITTED','APPROVED','ORDERED') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query31(const Db& db, Args&&... args)
    {
        static const std::string sql =  procurementSelect() + "WHERE p.id = $1 AND p.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementRequests(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT r.id::text AS id, r.member_id::text AS member_id, m.username, " "r.title, r.description, r.estimated_cost_usd_cents, r.status, " "r.decision_note, r.created_at::text AS created_at, " "r.decided_at::text AS decided_at " "FROM procurement_requests r JOIN members m ON m.id = r.member_id " "WHERE r.organization_id = $1 AND ($2 = '' OR r.status = $2) " "AND (NOT $3::bool OR r.member_id = $4) " "ORDER BY r.created_at DESC LIMIT $5::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertProcurementRequests(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO procurement_requests " "(organization_id, member_id, title, description, " " estimated_cost_usd_cents) " "VALUES ($1, $2, $3, $4, $5::bigint) RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementRequests2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT r.id::text AS id, r.member_id::text AS member_id, m.username, " "r.title, r.description, r.estimated_cost_usd_cents, r.status, " "r.decision_note, r.created_at::text AS created_at, " "r.decided_at::text AS decided_at " "FROM procurement_requests r JOIN members m ON m.id = r.member_id " "WHERE r.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateProcurementRequests(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE procurement_requests SET status = $2, decision_note = $3, " "decided_by = $4, decided_at = now() WHERE id = $1 " "AND organization_id = $5 AND status = 'OPEN' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectProcurementRequests3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT r.id::text AS id, r.member_id::text AS member_id, m.username, " "r.title, r.description, r.estimated_cost_usd_cents, r.status, " "r.decision_note, r.created_at::text AS created_at, " "r.decided_at::text AS decided_at " "FROM procurement_requests r JOIN members m ON m.id = r.member_id " "WHERE r.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopItems2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, asset_id::text AS asset_id, title, description, " "condition, image_reference, price_minor, quantity_available, " "quantity_reserved, status, created_at::text AS created_at " "FROM treasury_shop_items WHERE organization_id = $1 AND status = 'ACTIVE' " "AND quantity_available > quantity_reserved ORDER BY title";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAssets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, quantity, status FROM assets " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopItems3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM treasury_shop_items WHERE asset_id = $1 " "AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertTreasuryShopItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO treasury_shop_items " "(organization_id, asset_id, title, description, condition, " " image_reference, price_minor, quantity_available, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7::bigint, $8, $9) " "RETURNING id::text AS id, created_at::text AS created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopItems3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_items SET status = 'WITHDRAWN' " "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE' " "AND quantity_reserved = 0 RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query42(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.organization_id = $1 AND (NOT $2::bool OR " "o.buyer_member_id = $3) ORDER BY o.created_at DESC LIMIT $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query43(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopItems4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, title, price_minor, quantity_available, " "quantity_reserved, status FROM treasury_shop_items " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertTreasuryShopOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO treasury_shop_orders " "(organization_id, item_id, buyer_member_id, quantity, " " unit_price_minor, total_minor) " "VALUES ($1, $2, $3, $4, $5::bigint, $6::bigint) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET ledger_transaction_id = $2 " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopItems4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_items SET quantity_reserved = " "quantity_reserved + $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query48(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT buyer_member_id::text AS buyer, status " "FROM treasury_shop_orders WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET delivery_note = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query51(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT buyer_member_id::text AS buyer, status " "FROM treasury_shop_orders WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query53(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT buyer_member_id::text AS buyer, status " "FROM treasury_shop_orders WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET status = 'DISPUTED', " "dispute_reason = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query56(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectTreasuryShopOrders6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT status FROM treasury_shop_orders WHERE id = $1 " "AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateTreasuryShopOrders6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE treasury_shop_orders SET resolution_note = $2, " "resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query59(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string procurementSelect()
    {
        return "SELECT p.id::text AS id, p.category_code, c.name AS category_name, "
               "p.supplier_id::text AS supplier_id, s.name AS supplier_name, "
               "p.title, p.description, p.quantity, p.estimated_cost_usd_cents, "
               "p.actual_cost_usd_cents, p.status, "
               "requester.username AS requested_by_username, "
               "approver.username AS approved_by_username, "
               "p.receipt_reference, p.cancel_reason, "
               "p.created_at::text AS created_at, p.decided_at::text AS decided_at, "
               "p.ordered_at::text AS ordered_at, p.received_at::text AS received_at "
               "FROM procurement_proposals p "
               "JOIN procurement_categories c ON c.code = p.category_code "
               "LEFT JOIN procurement_suppliers s ON s.id = p.supplier_id "
               "JOIN members requester ON requester.id = p.requested_by "
               "LEFT JOIN members approver ON approver.id = p.approved_by ";
    }

    static std::string orderSelect()
    {
        return "SELECT o.id::text AS id, o.item_id::text AS item_id, "
               "i.title AS item_title, o.buyer_member_id::text AS buyer_member_id, "
               "m.username AS buyer_username, o.quantity, o.unit_price_minor, "
               "o.total_minor, o.status, o.delivery_note, o.dispute_reason, "
               "o.resolution_note, o.created_at::text AS created_at, "
               "o.delivered_at::text AS delivered_at, o.resolved_at::text AS resolved_at "
               "FROM treasury_shop_orders o "
               "JOIN treasury_shop_items i ON i.id = o.item_id "
               "JOIN members m ON m.id = o.buyer_member_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
