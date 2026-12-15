#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class CardMarketServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT i.id::text AS id, i.owner_member_id::text AS owner, " "i.locked, i.destroyed_at, d.tradable " "FROM card_instances i JOIN card_definitions d " " ON d.id = i.definition_id " "WHERE i.id = $1 AND i.organization_id = $2 FOR UPDATE OF i";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET owner_member_id = $2, locked = false " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, actor_member_id, " " counterparty_member_id, note) " "VALUES ($1, $2, 'SOLD', $3, $4, $5)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query4(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.id = $1 AND l.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpBalances(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT u.earned, u.deterministic FROM xp_balances u " "JOIN card_listings l ON l.buyer_member_id = u.member_id " "WHERE l.id = $1 AND u.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query6(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.organization_id = $1 AND l.status = 'ACTIVE' " "AND ($2 = '' OR d.rarity = $2) " "AND ($3 = '' OR c.code = $3) " "ORDER BY l.price_xp, l.created_at LIMIT $4::int OFFSET $5::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM card_listings l " "JOIN card_instances i ON i.id = l.instance_id " "JOIN card_definitions d ON d.id = i.definition_id " "JOIN archive_collections c ON c.id = d.collection_id " "WHERE l.organization_id = $1 AND l.status = 'ACTIVE' " "AND ($2 = '' OR d.rarity = $2) AND ($3 = '' OR c.code = $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query8(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.organization_id = $1 AND l.seller_member_id = $2 " "ORDER BY l.created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT instance_id::text AS instance_id FROM card_listings " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings3(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT 1 FROM card_listings WHERE instance_id = $1 " "AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET locked = true WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'REJECTED', " "resolved_at = now() WHERE instance_id = $1 " "AND status = 'PENDING'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardListings(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO card_listings " "(organization_id, seller_member_id, instance_id, price_xp) " "VALUES ($1, $2, $3, $4) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents2(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, actor_member_id, " " note) VALUES ($1, $2, 'LISTED', $3, $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings4(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, instance_id::text AS instance_id, " "seller_member_id::text AS seller, status " "FROM card_listings WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardListings(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_listings SET status = 'CANCELLED' WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances3(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET locked = false WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents3(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, actor_member_id, " " note) VALUES ($1, $2, 'UNLISTED', $3, 'Listing cancelled')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings5(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT id::text AS id, instance_id::text AS instance_id, " "seller_member_id::text AS seller, price_xp, status " "FROM card_listings WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardListings2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_listings SET status = 'SOLD', buyer_member_id = " "$2, fee_xp = $3, seller_xp = $4, sold_at = now() " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'REJECTED', " "resolved_at = now() WHERE instance_id = (" " SELECT instance_id FROM card_listings WHERE id = $1) " "AND status = 'PENDING'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardOffers(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT instance_id::text AS instance_id, price_xp " "FROM card_offers WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query23(const Db& db, Args&&... args)
    {
        static const std::string sql = offerSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardOffers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO card_offers " "(organization_id, instance_id, buyer_member_id, price_xp) " "VALUES ($1, $2, $3, $4) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query25(const Db& db, Args&&... args)
    {
        static const std::string sql = offerSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query26(const Db& db, Args&&... args)
    {
        static const std::string sql =  offerSelect() + "WHERE o.organization_id = $1 AND i.owner_member_id = $2 " "AND o.status = 'PENDING' ORDER BY o.created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query27(const Db& db, Args&&... args)
    {
        static const std::string sql =  offerSelect() + "WHERE o.organization_id = $1 AND o.buyer_member_id = $2 " "ORDER BY o.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query28(const Db& db, Args&&... args)
    {
        static const std::string sql = offerSelect() + "WHERE o.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardOffers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT o.id::text AS id, o.instance_id::text AS instance_id, " "o.buyer_member_id::text AS buyer, o.price_xp, o.status, " "o.offer_type, i.owner_member_id::text AS owner " "FROM card_offers o JOIN card_instances i ON i.id = o.instance_id " "WHERE o.id = $1 AND o.organization_id = $2 FOR UPDATE OF o";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers3(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'REJECTED', " "resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers4(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'COUNTERED', " "counter_price_xp = $2, resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardOffers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO card_offers " "(organization_id, instance_id, buyer_member_id, price_xp, " " offer_type, parent_offer_id) " "VALUES ($1, $2, $3, $4, 'SELLER_COUNTER', $5) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardListings3(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_listings SET status = 'CANCELLED' " "WHERE instance_id = $1 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers5(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'ACCEPTED', " "resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardOffers6(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_offers SET status = 'REJECTED', " "resolved_at = now() WHERE instance_id = $1 " "AND status = 'PENDING' AND id <> $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardSwaps(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT offered_instance_id::text AS offered, " " requested_instance_id::text AS requested " "FROM card_swaps WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query37(const Db& db, Args&&... args)
    {
        static const std::string sql = swapSelect() + "WHERE w.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardSwaps2(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT 1 FROM card_swaps WHERE status = 'PENDING' " "AND (offered_instance_id IN ($1, $2) " " OR requested_instance_id IN ($1, $2))";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardSwaps(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO card_swaps " "(organization_id, initiator_member_id, recipient_member_id, " " offered_instance_id, requested_instance_id) " "VALUES ($1, $2, $3, $4, $5) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query40(const Db& db, Args&&... args)
    {
        static const std::string sql = swapSelect() + "WHERE w.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query41(const Db& db, Args&&... args)
    {
        static const std::string sql =  swapSelect() + "WHERE w.organization_id = $1 " "AND (w.initiator_member_id = $2 OR w.recipient_member_id = $2) " "ORDER BY w.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardSwaps3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, initiator_member_id::text AS initiator, " "recipient_member_id::text AS recipient, " "offered_instance_id::text AS offered, " "requested_instance_id::text AS requested, status " "FROM card_swaps WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardSwaps(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_swaps SET status = 'REJECTED', " "resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances4(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET owner_member_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardInstances5(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_instances SET owner_member_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertCardInstanceEvents4(const Db& db, Args&&... args)
    {
        static const std::string sql = "INSERT INTO card_instance_events " "(organization_id, instance_id, event_type, " " actor_member_id, counterparty_member_id, note) " "VALUES ($1, $2, 'TRADED', $3, $4, 'Direct swap')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateCardSwaps2(const Db& db, Args&&... args)
    {
        static const std::string sql = "UPDATE card_swaps SET status = 'ACCEPTED', " "resolved_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query48(const Db& db, Args&&... args)
    {
        static const std::string sql =  listingSelect() + "WHERE l.organization_id = $1 AND l.status = 'SOLD' " "AND (l.seller_member_id = $2 OR l.buyer_member_id = $2) " "ORDER BY l.sold_at DESC LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectCardListings6(const Db& db, Args&&... args)
    {
        static const std::string sql = "SELECT count(*) AS total FROM card_listings " "WHERE organization_id = $1 AND status = 'SOLD' " "AND (seller_member_id = $2 OR buyer_member_id = $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string listingSelect()
    {
        return "SELECT l.id::text AS id, l.price_xp, l.status, l.fee_xp, "
               "l.seller_xp, l.instance_id::text AS instance_id, " +
               infrastructure::sqlUtc("l.created_at") + " AS created_at, " + infrastructure::sqlUtc("l.sold_at") +
               " AS sold_at, s.username AS seller_username, "
               "b.username AS buyer_username, i.treatment, i.edition, "
               "d.id::text AS definition_id, d.code, d.name, d.rarity, "
               "d.art_style, d.accent_color, d.flavor_text, "
               "c.code AS collection_code, c.name AS collection_name "
               "FROM card_listings l "
               "JOIN card_instances i ON i.id = l.instance_id "
               "JOIN card_definitions d ON d.id = i.definition_id "
               "JOIN archive_collections c ON c.id = d.collection_id "
               "JOIN members s ON s.id = l.seller_member_id "
               "LEFT JOIN members b ON b.id = l.buyer_member_id ";
    }

    static std::string offerSelect()
    {
        return "SELECT o.id::text AS id, o.instance_id::text AS instance_id, "
               "o.buyer_member_id::text AS buyer_member_id, o.price_xp, "
               "o.status, o.offer_type, o.counter_price_xp, "
               "o.parent_offer_id::text AS parent_offer_id, " +
               infrastructure::sqlUtc("o.created_at") +
               " AS created_at, buyer.username AS buyer_username, "
               "owner.username AS owner_username, d.name, d.rarity, d.code, "
               "d.art_style, d.accent_color "
               "FROM card_offers o "
               "JOIN card_instances i ON i.id = o.instance_id "
               "JOIN card_definitions d ON d.id = i.definition_id "
               "JOIN members buyer ON buyer.id = o.buyer_member_id "
               "JOIN members owner ON owner.id = i.owner_member_id ";
    }

    static std::string swapSelect()
    {
        return "SELECT w.id::text AS id, "
               "w.initiator_member_id::text AS initiator_member_id, "
               "initiator.username AS initiator_username, "
               "w.recipient_member_id::text AS recipient_member_id, "
               "recipient.username AS recipient_username, "
               "w.offered_instance_id::text AS offered_instance_id, "
               "w.requested_instance_id::text AS requested_instance_id, "
               "od.name AS offered_card, rd.name AS requested_card, w.status, " +
               infrastructure::sqlUtc("w.created_at") +
               " AS created_at FROM card_swaps w "
               "JOIN members initiator ON initiator.id = w.initiator_member_id "
               "JOIN members recipient ON recipient.id = w.recipient_member_id "
               "JOIN card_instances oi ON oi.id = w.offered_instance_id "
               "JOIN card_definitions od ON od.id = oi.definition_id "
               "JOIN card_instances ri ON ri.id = w.requested_instance_id "
               "JOIN card_definitions rd ON rd.id = ri.definition_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
