#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class PrintServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectPrintOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT buyer.member_id::text AS member_id, buyer.total_minor, " "buyer.status, buyer.refund_transaction_id::text AS refund_id " "FROM print_orders buyer WHERE buyer.id = $1 AND buyer.organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'REFUNDED', resolution_note = $2, " "refund_transaction_id = $3, resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  editionSelect() + "WHERE e.organization_id = $1 AND ($2::bool OR e.status = 'ACTIVE') " "ORDER BY e.status, e.name";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardDefinitions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, print_eligible FROM card_definitions " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertPrintEditions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO print_editions " "(organization_id, card_definition_id, code, name, price_minor, " " quantity_limit, design, created_by) " "VALUES ($1, $2, $3, $4, $5::bigint, $6, $7::jsonb, $8) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query6(const Db& db, Args&&... args)
    {
        static const std::string sql =  editionSelect() + "WHERE e.id = $1 AND e.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPrintEditions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, status FROM print_editions " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintEditions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_editions SET status = $2, " "authorization_reference = CASE WHEN $3 = '' " " THEN authorization_reference ELSE $3 END WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query9(const Db& db, Args&&... args)
    {
        static const std::string sql =  editionSelect() + "WHERE e.id = $1 AND e.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query10(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.organization_id = $1 AND (NOT $2::bool OR " "o.member_id = $3) ORDER BY o.created_at DESC LIMIT $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query11(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPrintEditions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, price_minor, quantity_limit, status " "FROM print_editions WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertPrintOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO print_orders " "(organization_id, edition_id, member_id, quantity, " " unit_price_minor, total_minor, delivery_address) " "VALUES ($1, $2, $3, $4, $5::bigint, $6::bigint, $7) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET ledger_transaction_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query15(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'APPROVED', approved_by = $3, " "approved_at = now() WHERE id = $1 AND organization_id = $2 " "AND status = 'SUBMITTED' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query17(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'IN_PRODUCTION', batch_code = $3, " "produced_at = now() WHERE id = $1 AND organization_id = $2 " "AND status = 'APPROVED' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query19(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'READY', ready_at = now() " "WHERE id = $1 AND organization_id = $2 AND status = 'IN_PRODUCTION' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query21(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'DELIVERED', delivered_at = now(), " "resolution_note = CASE WHEN $3 = '' THEN resolution_note ELSE $3 END " "WHERE id = $1 AND organization_id = $2 AND status = 'READY' " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query23(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPrintOrders2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id, status FROM print_orders " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query25(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'REPRINT_REQUESTED', " "defect_note = $3 WHERE id = $1 AND organization_id = $2 " "AND member_id = $4 AND status = 'DELIVERED' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query27(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectPrintOrders3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT status FROM print_orders WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET status = 'APPROVED', batch_code = '', " "produced_at = NULL, ready_at = NULL, delivered_at = NULL, " "resolution_note = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query30(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updatePrintOrders9(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE print_orders SET carrier = $3, tracking_number = $4, " "external_order_reference = $5, shipped_at = COALESCE(shipped_at, now()) " "WHERE id = $1 AND organization_id = $2 " "AND status IN ('READY','DELIVERED') RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query32(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.id = $1 AND o.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query33(const Db& db, Args&&... args)
    {
        static const std::string sql =  orderSelect() + "WHERE o.organization_id = $1 AND o.batch_code = $2 " "AND o.status NOT IN ('CANCELLED','REFUNDED') " "ORDER BY o.created_at, o.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string editionSelect()
    {
        return "SELECT e.id::text AS id, e.card_definition_id::text AS card_definition_id, "
               "d.code AS card_code, d.name AS card_name, d.rarity AS card_rarity, "
               "e.code, e.name, e.status, e.price_minor, e.quantity_limit, "
               "e.design::text AS design, e.authorization_reference, "
               "e.created_at::text AS created_at "
               "FROM print_editions e JOIN card_definitions d ON d.id = e.card_definition_id ";
    }

    static std::string orderSelect()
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

};

}  // namespace dcms::infrastructure::repositories
