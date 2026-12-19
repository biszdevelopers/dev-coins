#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AbuseFlagServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectEvidenceItems(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT sha256, COUNT(*) AS copies, " "string_agg(id::text, ',' ORDER BY created_at) AS ids " "FROM evidence_items WHERE organization_id = $1 " "AND status <> 'DELETED' GROUP BY sha256 HAVING COUNT(*) > 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAbuseFlags(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO abuse_flags " "(organization_id, kind, severity, reference_type, reference_id, details) " "VALUES ($1, 'DUPLICATE_EVIDENCE', 'MEDIUM', 'EVIDENCE_SHA256', $2, $3) " "ON CONFLICT (organization_id, kind, reference_type, reference_id) " "DO NOTHING RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows withQuery3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "WITH transfers AS (" " SELECT t.id AS transaction_id, t.created_at, " " sender.owner_member_id AS sender, " " receiver.owner_member_id AS receiver " " FROM ledger_transactions t " " JOIN ledger_entries debit ON debit.transaction_id = t.id " " AND debit.amount < 0 " " JOIN wallets sender ON sender.id = debit.wallet_id " " AND sender.kind = 'MEMBER' " " JOIN ledger_entries credit ON credit.transaction_id = t.id " " AND credit.amount > 0 " " JOIN wallets receiver ON receiver.id = credit.wallet_id " " AND receiver.kind = 'MEMBER' " " WHERE t.organization_id = $1 AND t.kind = 'TRANSFER'" ") " "SELECT CAST(a.sender AS TEXT) AS sender, CAST(a.receiver AS TEXT) AS receiver, " " LEAST(CAST(a.sender AS TEXT), CAST(a.receiver AS TEXT)) || ':' || " " GREATEST(CAST(a.sender AS TEXT), CAST(a.receiver AS TEXT)) AS pair_key, " " sa.username AS sender_username, " " sb.username AS receiver_username, " " COUNT(DISTINCT a.transaction_id) AS round_trips " "FROM transfers a " "JOIN transfers b ON b.sender = a.receiver AND b.receiver = a.sender " " AND b.created_at > a.created_at " " AND b.created_at <= a.created_at + interval '24 hours' " "JOIN members sa ON sa.id = a.sender " "JOIN members sb ON sb.id = a.receiver " "GROUP BY a.sender, a.receiver, sa.username, sb.username";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAbuseFlags2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO abuse_flags " "(organization_id, kind, severity, reference_type, reference_id, details) " "VALUES ($1, 'CIRCULAR_TRANSFER', 'MEDIUM', 'MEMBER_PAIR', $2, $3) " "ON CONFLICT (organization_id, kind, reference_type, reference_id) " "DO NOTHING RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT l2.id::text AS listing_id, l1.buyer_member_id::text AS member_id, " " m.username, d.name AS card_name, " " l1.sold_at::text AS sold_at, l2.created_at::text AS relisted_at " "FROM card_listings l1 " "JOIN card_instances i1 ON i1.id = l1.instance_id " "JOIN card_listings l2 ON l2.organization_id = l1.organization_id " " AND l2.seller_member_id = l1.buyer_member_id " "JOIN card_instances i2 ON i2.id = l2.instance_id " " AND i2.definition_id = i1.definition_id " "JOIN card_definitions d ON d.id = i1.definition_id " "JOIN members m ON m.id = l1.buyer_member_id " "WHERE l1.organization_id = $1 AND l1.status = 'SOLD' " "AND l1.buyer_member_id IS NOT NULL AND l1.sold_at IS NOT NULL " "AND l2.created_at > l1.sold_at " "AND l2.created_at <= l1.sold_at + interval '24 hours' " "LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAbuseFlags3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO abuse_flags " "(organization_id, kind, severity, subject_member_id, " " reference_type, reference_id, details) " "VALUES ($1, 'RAPID_CARD_RESALE', 'LOW', " " NULLIF($2, '')::uuid, 'CARD_LISTING', $3, $4) " "ON CONFLICT (organization_id, kind, reference_type, reference_id) " "DO NOTHING RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT CAST(a.seller_member_id AS TEXT) AS seller, " "CAST(a.buyer_member_id AS TEXT) AS buyer, " "seller.username AS seller_username, buyer.username AS buyer_username, " "LEAST(CAST(a.seller_member_id AS TEXT), CAST(a.buyer_member_id AS TEXT)) || ':' || " "GREATEST(CAST(a.seller_member_id AS TEXT), CAST(a.buyer_member_id AS TEXT)) AS pair_key, " "COUNT(DISTINCT a.id) AS round_trips " "FROM card_listings a " "JOIN card_listings b ON b.organization_id = a.organization_id " " AND b.seller_member_id = a.buyer_member_id " " AND b.buyer_member_id = a.seller_member_id " " AND b.sold_at > a.sold_at " " AND b.sold_at <= a.sold_at + interval '24 hours' " "JOIN members seller ON seller.id = a.seller_member_id " "JOIN members buyer ON buyer.id = a.buyer_member_id " "WHERE a.organization_id = $1 AND a.status = 'SOLD' " " AND b.status = 'SOLD' " "GROUP BY a.seller_member_id, a.buyer_member_id, " "seller.username, buyer.username";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAbuseFlags4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO abuse_flags " "(organization_id, kind, severity, reference_type, reference_id, details) " "VALUES ($1, 'CIRCULAR_CARD_TRADE', 'MEDIUM', 'MEMBER_PAIR', $2, $3) " "ON CONFLICT (organization_id, kind, reference_type, reference_id) " "DO NOTHING RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query9(const Db& db, Args&&... args)
    {
        static const std::string sql =  flagSelect() + "WHERE f.id = $1 AND f.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query10(const Db& db, Args&&... args)
    {
        static const std::string sql =  flagSelect() + "WHERE f.organization_id = $1 " "ORDER BY (f.status = 'OPEN') DESC, f.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAbuseFlags(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT subject_member_id::text AS subject_member_id, status " "FROM abuse_flags WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAbuseFlags(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE abuse_flags SET status = $2, reviewed_by = $3, " "review_note = $4, reviewed_at = now() " "WHERE id = $1 AND status = 'OPEN'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id FROM organizations ORDER BY created_at LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string flagSelect()
    {
        return "SELECT f.id::text AS id, f.kind, f.severity, "
               "f.subject_member_id::text AS subject_member_id, "
               "subject.username AS subject_username, f.reference_type, "
               "f.reference_id, f.details, f.status, f.created_at::text AS created_at, "
               "reviewer.username AS reviewed_by, "
               "f.reviewed_at::text AS reviewed_at, f.review_note "
               "FROM abuse_flags f "
               "LEFT JOIN members subject ON subject.id = f.subject_member_id "
               "LEFT JOIN members reviewer ON reviewer.id = f.reviewed_by ";
    }

};

}  // namespace dcms::infrastructure::repositories
