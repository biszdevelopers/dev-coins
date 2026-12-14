#include "application/archive/CardMarketService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

#include "application/archive/ArchiveService.h"
#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/archive/ArchiveEconomy.h"
#include "domain/archive/PullEngine.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

using drogon::orm::Row;
using infrastructure::Transaction;
using infrastructure::Database;

bool looksLikeId(const std::string& value)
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
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (value[index] != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }
    return true;
}

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

Json::Value optionalText(const Row& row, const std::string& column)
{
    if (row[column].isNull())
        return Json::Value::null;
    return Json::Value(row[column].as<std::string>());
}

std::string listingSelect()
{
    return "SELECT l.id::text AS id, l.price_xp, l.status, l.fee_xp, "
           "l.seller_xp, l.instance_id::text AS instance_id, " +
           web::sqlUtc("l.created_at") + " AS created_at, " + web::sqlUtc("l.sold_at") +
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

Json::Value listingJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["price_xp"] = number(row["price_xp"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["fee_xp"] =
        row["fee_xp"].isNull() ? Json::Value::null : number(row["fee_xp"].as<std::int64_t>());
    item["seller_xp"] =
        row["seller_xp"].isNull() ? Json::Value::null : number(row["seller_xp"].as<std::int64_t>());
    item["instance_id"] = row["instance_id"].as<std::string>();
    item["definition_id"] = row["definition_id"].as<std::string>();
    item["code"] = row["code"].as<std::string>();
    item["name"] = row["name"].as<std::string>();
    item["rarity"] = row["rarity"].as<std::string>();
    item["treatment"] = row["treatment"].as<std::string>();
    item["edition"] = row["edition"].as<std::string>();
    item["art_style"] = row["art_style"].as<std::string>();
    item["accent_color"] = row["accent_color"].as<std::string>();
    item["flavor_text"] = row["flavor_text"].as<std::string>();
    item["collection_code"] = row["collection_code"].as<std::string>();
    item["collection_name"] = row["collection_name"].as<std::string>();
    item["seller_username"] = row["seller_username"].as<std::string>();
    item["buyer_username"] = optionalText(row, "buyer_username");
    item["created_at"] = row["created_at"].as<std::string>();
    item["sold_at"] = optionalText(row, "sold_at");
    return item;
}

std::string offerSelect()
{
    return "SELECT o.id::text AS id, o.instance_id::text AS instance_id, "
           "o.buyer_member_id::text AS buyer_member_id, o.price_xp, "
           "o.status, o.offer_type, o.counter_price_xp, "
           "o.parent_offer_id::text AS parent_offer_id, " +
           web::sqlUtc("o.created_at") +
           " AS created_at, buyer.username AS buyer_username, "
           "owner.username AS owner_username, d.name, d.rarity, d.code, "
           "d.art_style, d.accent_color "
           "FROM card_offers o "
           "JOIN card_instances i ON i.id = o.instance_id "
           "JOIN card_definitions d ON d.id = i.definition_id "
           "JOIN members buyer ON buyer.id = o.buyer_member_id "
           "JOIN members owner ON owner.id = i.owner_member_id ";
}

Json::Value offerJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["instance_id"] = row["instance_id"].as<std::string>();
    item["buyer_member_id"] = row["buyer_member_id"].as<std::string>();
    item["buyer_username"] = row["buyer_username"].as<std::string>();
    item["owner_username"] = row["owner_username"].as<std::string>();
    item["price_xp"] = number(row["price_xp"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["offer_type"] = row["offer_type"].as<std::string>();
    item["counter_price_xp"] = row["counter_price_xp"].isNull()
                                   ? Json::Value::null
                                   : number(row["counter_price_xp"].as<std::int64_t>());
    item["parent_offer_id"] = optionalText(row, "parent_offer_id");
    item["card_code"] = row["code"].as<std::string>();
    item["name"] = row["name"].as<std::string>();
    item["rarity"] = row["rarity"].as<std::string>();
    item["art_style"] = row["art_style"].as<std::string>();
    item["accent_color"] = row["accent_color"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

Json::Value swapJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["initiator_member_id"] = row["initiator_member_id"].as<std::string>();
    item["initiator_username"] = row["initiator_username"].as<std::string>();
    item["recipient_member_id"] = row["recipient_member_id"].as<std::string>();
    item["recipient_username"] = row["recipient_username"].as<std::string>();
    item["offered_instance_id"] = row["offered_instance_id"].as<std::string>();
    item["requested_instance_id"] = row["requested_instance_id"].as<std::string>();
    item["offered_card"] = row["offered_card"].as<std::string>();
    item["requested_card"] = row["requested_card"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

std::string swapSelect()
{
    return "SELECT w.id::text AS id, "
           "w.initiator_member_id::text AS initiator_member_id, "
           "initiator.username AS initiator_username, "
           "w.recipient_member_id::text AS recipient_member_id, "
           "recipient.username AS recipient_username, "
           "w.offered_instance_id::text AS offered_instance_id, "
           "w.requested_instance_id::text AS requested_instance_id, "
           "od.name AS offered_card, rd.name AS requested_card, w.status, " +
           web::sqlUtc("w.created_at") +
           " AS created_at FROM card_swaps w "
           "JOIN members initiator ON initiator.id = w.initiator_member_id "
           "JOIN members recipient ON recipient.id = w.recipient_member_id "
           "JOIN card_instances oi ON oi.id = w.offered_instance_id "
           "JOIN card_definitions od ON od.id = oi.definition_id "
           "JOIN card_instances ri ON ri.id = w.requested_instance_id "
           "JOIN card_definitions rd ON rd.id = ri.definition_id ";
}

struct LockedInstance
{
    std::string id;
    std::string ownerId;
    bool locked{false};
    bool destroyed{false};
    bool tradable{false};
};

LockedInstance lockInstance(Transaction& transaction, const std::string& organizationId,
                            const std::string& instanceId)
{
    auto rows =
        transaction.execSqlSync("SELECT i.id::text AS id, i.owner_member_id::text AS owner, "
                                "i.locked, i.destroyed_at, d.tradable "
                                "FROM card_instances i JOIN card_definitions d "
                                "  ON d.id = i.definition_id "
                                "WHERE i.id = $1 AND i.organization_id = $2 FOR UPDATE OF i",
                                instanceId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    LockedInstance instance;
    instance.id = rows[0]["id"].as<std::string>();
    instance.ownerId = rows[0]["owner"].as<std::string>();
    instance.locked = rows[0]["locked"].as<bool>();
    instance.destroyed = !rows[0]["destroyed_at"].isNull();
    instance.tradable = rows[0]["tradable"].as<bool>();
    if (instance.destroyed)
        throw web::ApiError(409, "CARD_DISMANTLED", "This card was dismantled");
    if (!instance.tradable)
        throw web::ApiError(422, "CARD_NOT_TRADABLE", "This card cannot be traded");
    return instance;
}

Json::Value settleSale(Transaction& transaction, const std::string& organizationId,
                       const std::string& buyerId, const std::string& sellerId,
                       const std::string& instanceId, std::int64_t priceXp,
                       const std::string& referenceType, const std::string& referenceId)
{
    if (buyerId == sellerId)
        throw web::ApiError(422, "SELF_TRADE", "A member cannot buy their own card");
    LockedInstance instance = lockInstance(transaction, organizationId, instanceId);
    if (instance.ownerId != sellerId)
        throw web::ApiError(409, "OWNERSHIP_CHANGED", "The seller no longer owns this card");
    const std::int64_t fee = domain::marketplaceFee(priceXp);
    const std::int64_t proceeds = priceXp - fee;
    XpService::spend(transaction, organizationId, buyerId, priceXp, "EXPENDITURE", "Card purchase",
                     referenceType, referenceId);
    XpService::appendEvent(transaction, organizationId, sellerId, 0, proceeds, "MARKET_SALE",
                           "Card sale (fee " + std::to_string(fee) + " XP)", referenceType,
                           referenceId, sellerId);
    transaction.execSqlSync("UPDATE card_instances SET owner_member_id = $2, locked = false "
                            "WHERE id = $1",
                            instanceId, buyerId);
    transaction.execSqlSync("INSERT INTO card_instance_events "
                            "(organization_id, instance_id, event_type, actor_member_id, "
                            " counterparty_member_id, note) "
                            "VALUES ($1, $2, 'SOLD', $3, $4, $5)",
                            organizationId, instanceId, sellerId, buyerId,
                            "Sold for " + std::to_string(priceXp) + " XP");
    ArchiveService::grantAutomaticAchievement(transaction, organizationId, sellerId, "FIRST_SALE",
                                              referenceId);
    Json::Value payload;
    payload["price_xp"] = number(priceXp);
    payload["fee_xp"] = number(fee);
    payload["seller_xp"] = number(proceeds);
    payload["buyer_id"] = buyerId;
    payload["seller_id"] = sellerId;
    payload["instance_id"] = instanceId;
    infrastructure::appendAuditEvent(transaction, organizationId, buyerId, "CARD_SOLD",
                                     "card_instance", instanceId, payload);
    Json::Value result;
    result["instance_id"] = instanceId;
    result["price_xp"] = number(priceXp);
    result["fee_xp"] = number(fee);
    result["seller_xp"] = number(proceeds);
    return result;
}

Json::Value saleResponse(Transaction& transaction, const std::string& organizationId,
                         const std::string& listingId)
{
    auto rows = transaction.execSqlSync(
        listingSelect() + "WHERE l.id = $1 AND l.organization_id = $2", listingId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "LISTING_NOT_FOUND", "Listing not found");
    Json::Value result;
    result["listing"] = listingJson(rows[0]);
    auto buyer = transaction.execSqlSync("SELECT u.earned, u.deterministic FROM xp_balances u "
                                         "JOIN card_listings l ON l.buyer_member_id = u.member_id "
                                         "WHERE l.id = $1 AND u.organization_id = $2",
                                         listingId, organizationId);
    if (!buyer.empty())
    {
        Json::Value xp;
        xp["earned"] = number(buyer[0]["earned"].as<std::int64_t>());
        xp["deterministic"] = number(buyer[0]["deterministic"].as<std::int64_t>());
        result["buyer_xp"] = xp;
    }
    return result;
}

} // namespace

Json::Value CardMarketService::listings(const AuthContext& context, const std::string& rarity,
                                        const std::string& collectionCode, int limit, int offset)
{
    if (!rarity.empty())
    {
        try
        {
            domain::parseRarity(rarity);
        }
        catch (...)
        {
            throw web::ApiError(400, "INVALID_FIELD", "rarity is not valid");
        }
    }
    auto& client = Database::client();
    auto rows = client.execSqlSync(
        listingSelect() + "WHERE l.organization_id = $1 AND l.status = 'ACTIVE' "
                          "AND ($2 = '' OR d.rarity = $2) "
                          "AND ($3 = '' OR c.code = $3) "
                          "ORDER BY l.price_xp, l.created_at LIMIT $4::int OFFSET $5::int",
        context.member.organizationId, rarity, collectionCode, limit, offset);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(listingJson(row));
    auto totals = client.execSqlSync("SELECT count(*) AS total FROM card_listings l "
                                     "JOIN card_instances i ON i.id = l.instance_id "
                                     "JOIN card_definitions d ON d.id = i.definition_id "
                                     "JOIN archive_collections c ON c.id = d.collection_id "
                                     "WHERE l.organization_id = $1 AND l.status = 'ACTIVE' "
                                     "AND ($2 = '' OR d.rarity = $2) AND ($3 = '' OR c.code = $3)",
                                     context.member.organizationId, rarity, collectionCode);
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value CardMarketService::myListings(const AuthContext& context)
{
    auto rows = Database::client().execSqlSync(
        listingSelect() + "WHERE l.organization_id = $1 AND l.seller_member_id = $2 "
                          "ORDER BY l.created_at DESC",
        context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(listingJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value CardMarketService::listCard(const AuthContext& context,
                                        const std::string& idempotencyKey,
                                        const std::string& instanceId, std::int64_t priceXp)
{
    if (!looksLikeId(instanceId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    if (priceXp <= 0 || priceXp > 1000000000LL)
        throw web::ApiError(400, "INVALID_FIELD", "price_xp is outside the supported range");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "card_listing", idempotencyKey);
            if (existing)
            {
                auto stored = transaction.execSqlSync(
                    "SELECT instance_id::text AS instance_id FROM card_listings "
                    "WHERE id = $1",
                    *existing);
                if (stored.empty() || stored[0]["instance_id"].as<std::string>() != instanceId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different listing");
                return saleResponse(transaction, context.member.organizationId, *existing);
            }
            LockedInstance instance =
                lockInstance(transaction, context.member.organizationId, instanceId);
            if (instance.ownerId != context.member.id)
                throw web::ApiError(403, "FORBIDDEN", "You do not own this card");
            if (instance.locked)
                throw web::ApiError(409, "CARD_LOCKED", "The card is already listed or reserved");
            auto listed =
                transaction.execSqlSync("SELECT 1 FROM card_listings WHERE instance_id = $1 "
                                        "AND status = 'ACTIVE'",
                                        instanceId);
            if (!listed.empty())
                throw web::ApiError(409, "CARD_LOCKED", "The card is already listed");
            transaction.execSqlSync("UPDATE card_instances SET locked = true WHERE id = $1",
                                    instanceId);
            transaction.execSqlSync("UPDATE card_offers SET status = 'REJECTED', "
                                    "resolved_at = now() WHERE instance_id = $1 "
                                    "AND status = 'PENDING'",
                                    instanceId);
            auto inserted = transaction.execSqlSync(
                "INSERT INTO card_listings "
                "(organization_id, seller_member_id, instance_id, price_xp) "
                "VALUES ($1, $2, $3, $4) RETURNING id::text",
                context.member.organizationId, context.member.id, instanceId, priceXp);
            if (inserted.empty())
                throw std::runtime_error("listing insert failed");
            const std::string listingId = inserted[0]["id"].as<std::string>();
            transaction.execSqlSync("INSERT INTO card_instance_events "
                                    "(organization_id, instance_id, event_type, actor_member_id, "
                                    " note) VALUES ($1, $2, 'LISTED', $3, $4)",
                                    context.member.organizationId, instanceId, context.member.id,
                                    "Listed for " + std::to_string(priceXp) + " XP");
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "card_listing", idempotencyKey,
                                        listingId);
            return saleResponse(transaction, context.member.organizationId, listingId);
        });
}

Json::Value CardMarketService::cancelListing(const AuthContext& context,
                                             const std::string& listingId)
{
    if (!looksLikeId(listingId))
        throw web::ApiError(404, "LISTING_NOT_FOUND", "Listing not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto rows =
                transaction.execSqlSync("SELECT id::text AS id, instance_id::text AS instance_id, "
                                        "seller_member_id::text AS seller, status "
                                        "FROM card_listings WHERE id = $1 AND organization_id = $2 "
                                        "FOR UPDATE",
                                        listingId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "LISTING_NOT_FOUND", "Listing not found");
            if (rows[0]["seller"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN", "Only the seller may cancel this listing");
            if (rows[0]["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "LISTING_NOT_ACTIVE",
                                    "Only an active listing can be cancelled");
            const std::string instanceId = rows[0]["instance_id"].as<std::string>();
            transaction.execSqlSync("UPDATE card_listings SET status = 'CANCELLED' WHERE id = $1",
                                    listingId);
            transaction.execSqlSync("UPDATE card_instances SET locked = false WHERE id = $1",
                                    instanceId);
            transaction.execSqlSync("INSERT INTO card_instance_events "
                                    "(organization_id, instance_id, event_type, actor_member_id, "
                                    " note) VALUES ($1, $2, 'UNLISTED', $3, 'Listing cancelled')",
                                    context.member.organizationId, instanceId, context.member.id);
            Json::Value result;
            result["listing_id"] = listingId;
            result["status"] = "CANCELLED";
            return result;
        });
}

Json::Value CardMarketService::buyListing(const AuthContext& context,
                                          const std::string& idempotencyKey,
                                          const std::string& listingId)
{
    if (!looksLikeId(listingId))
        throw web::ApiError(404, "LISTING_NOT_FOUND", "Listing not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "card_purchase", idempotencyKey);
            if (existing)
            {
                if (*existing != listingId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different purchase");
                return saleResponse(transaction, context.member.organizationId, listingId);
            }
            auto rows =
                transaction.execSqlSync("SELECT id::text AS id, instance_id::text AS instance_id, "
                                        "seller_member_id::text AS seller, price_xp, status "
                                        "FROM card_listings WHERE id = $1 AND organization_id = $2 "
                                        "FOR UPDATE",
                                        listingId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "LISTING_NOT_FOUND", "Listing not found");
            if (rows[0]["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "LISTING_NOT_ACTIVE", "This listing is no longer active");
            const std::string sellerId = rows[0]["seller"].as<std::string>();
            if (sellerId == context.member.id)
                throw web::ApiError(422, "SELF_TRADE", "You cannot buy your own listing");
            const auto price = rows[0]["price_xp"].as<std::int64_t>();
            const Json::Value settlement = settleSale(
                transaction, context.member.organizationId, context.member.id, sellerId,
                rows[0]["instance_id"].as<std::string>(), price, "CARD_LISTING", listingId);
            const auto fee = settlement["fee_xp"].as<std::int64_t>();
            const auto proceeds = settlement["seller_xp"].as<std::int64_t>();
            transaction.execSqlSync("UPDATE card_listings SET status = 'SOLD', buyer_member_id = "
                                    "$2, fee_xp = $3, seller_xp = $4, sold_at = now() "
                                    "WHERE id = $1",
                                    listingId, context.member.id, fee, proceeds);
            transaction.execSqlSync("UPDATE card_offers SET status = 'REJECTED', "
                                    "resolved_at = now() WHERE instance_id = ("
                                    " SELECT instance_id FROM card_listings WHERE id = $1) "
                                    "AND status = 'PENDING'",
                                    listingId);
            NotificationService::notify(
                transaction, context.member.organizationId, sellerId, "CARD_SOLD", "Card sold",
                "Your listing sold for " + std::to_string(price) + " XP. You received " +
                    std::to_string(proceeds) + " XP.",
                "card_listing", listingId);
            NotificationService::notify(
                transaction, context.member.organizationId, context.member.id, "CARD_BOUGHT",
                "Card purchased", "The card was added to your binder.", "card_listing", listingId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "card_purchase", idempotencyKey,
                                        listingId);
            return saleResponse(transaction, context.member.organizationId, listingId);
        });
}

Json::Value CardMarketService::makeOffer(const AuthContext& context,
                                         const std::string& idempotencyKey,
                                         const std::string& instanceId, std::int64_t priceXp)
{
    if (!looksLikeId(instanceId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    if (priceXp <= 0 || priceXp > 1000000000LL)
        throw web::ApiError(400, "INVALID_FIELD", "price_xp is outside the supported range");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "card_offer", idempotencyKey);
            if (existing)
            {
                auto stored =
                    transaction.execSqlSync("SELECT instance_id::text AS instance_id, price_xp "
                                            "FROM card_offers WHERE id = $1",
                                            *existing);
                if (stored.empty() || stored[0]["instance_id"].as<std::string>() != instanceId ||
                    stored[0]["price_xp"].as<std::int64_t>() != priceXp)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different offer");
                auto rows = transaction.execSqlSync(offerSelect() + "WHERE o.id = $1", *existing);
                if (rows.empty())
                    throw web::ApiError(404, "OFFER_NOT_FOUND", "Offer not found");
                Json::Value result;
                result["offer"] = offerJson(rows[0]);
                return result;
            }
            LockedInstance instance =
                lockInstance(transaction, context.member.organizationId, instanceId);
            if (instance.ownerId == context.member.id)
                throw web::ApiError(422, "SELF_OFFER", "You cannot offer on your own card");
            if (instance.locked)
                throw web::ApiError(409, "CARD_LISTED",
                                    "The card is listed; buy the listing "
                                    "instead");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO card_offers "
                "(organization_id, instance_id, buyer_member_id, price_xp) "
                "VALUES ($1, $2, $3, $4) RETURNING id::text",
                context.member.organizationId, instanceId, context.member.id, priceXp);
            if (inserted.empty())
                throw std::runtime_error("offer insert failed");
            const std::string offerId = inserted[0]["id"].as<std::string>();
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "card_offer", idempotencyKey, offerId);
            NotificationService::notify(transaction, context.member.organizationId,
                                        instance.ownerId, "CARD_OFFER", "New card offer",
                                        context.member.username + " offered " +
                                            std::to_string(priceXp) + " XP for your card.",
                                        "card_offer", offerId);
            auto rows = transaction.execSqlSync(offerSelect() + "WHERE o.id = $1", offerId);
            Json::Value result;
            result["offer"] = rows.empty() ? Json::Value::null : offerJson(rows[0]);
            return result;
        });
}

Json::Value CardMarketService::offers(const AuthContext& context)
{
    auto received = Database::client().execSqlSync(
        offerSelect() + "WHERE o.organization_id = $1 AND i.owner_member_id = $2 "
                        "AND o.status = 'PENDING' ORDER BY o.created_at DESC",
        context.member.organizationId, context.member.id);
    auto sent = Database::client().execSqlSync(
        offerSelect() + "WHERE o.organization_id = $1 AND o.buyer_member_id = $2 "
                        "ORDER BY o.created_at DESC LIMIT 100",
        context.member.organizationId, context.member.id);
    Json::Value receivedItems(Json::arrayValue);
    for (const auto& row : received)
        receivedItems.append(offerJson(row));
    Json::Value sentItems(Json::arrayValue);
    for (const auto& row : sent)
        sentItems.append(offerJson(row));
    Json::Value result;
    result["received"] = receivedItems;
    result["sent"] = sentItems;
    return result;
}

Json::Value CardMarketService::respondOffer(const AuthContext& context,
                                            const std::string& idempotencyKey,
                                            const std::string& offerId, const std::string& action,
                                            std::int64_t counterPriceXp)
{
    if (!looksLikeId(offerId))
        throw web::ApiError(404, "OFFER_NOT_FOUND", "Offer not found");
    if (action != "accept" && action != "reject" && action != "counter")
        throw web::ApiError(400, "INVALID_FIELD", "action must be accept, reject, or counter");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "offer_respond", idempotencyKey);
            if (existing)
            {
                if (*existing != offerId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different offer");
                auto rows = transaction.execSqlSync(offerSelect() + "WHERE o.id = $1", offerId);
                Json::Value result;
                result["offer"] = rows.empty() ? Json::Value::null : offerJson(rows[0]);
                return result;
            }
            auto rows = transaction.execSqlSync(
                "SELECT o.id::text AS id, o.instance_id::text AS instance_id, "
                "o.buyer_member_id::text AS buyer, o.price_xp, o.status, "
                "o.offer_type, i.owner_member_id::text AS owner "
                "FROM card_offers o JOIN card_instances i ON i.id = o.instance_id "
                "WHERE o.id = $1 AND o.organization_id = $2 FOR UPDATE OF o",
                offerId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "OFFER_NOT_FOUND", "Offer not found");
            if (rows[0]["status"].as<std::string>() != "PENDING")
                throw web::ApiError(409, "OFFER_NOT_PENDING", "This offer is no longer pending");
            const std::string instanceId = rows[0]["instance_id"].as<std::string>();
            const std::string buyerId = rows[0]["buyer"].as<std::string>();
            const std::string ownerId = rows[0]["owner"].as<std::string>();
            const std::string offerType = rows[0]["offer_type"].as<std::string>();
            const bool isBuyerOffer = offerType == "BUYER_OFFER";
            if (isBuyerOffer && context.member.id != ownerId)
                throw web::ApiError(403, "FORBIDDEN", "Only the card owner may answer this offer");
            if (!isBuyerOffer && context.member.id != buyerId)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the buyer may answer this counteroffer");
            if (action == "counter" && !isBuyerOffer)
                throw web::ApiError(422, "COUNTER_NOT_ALLOWED",
                                    "A counteroffer cannot itself be countered");

            if (action == "reject")
            {
                transaction.execSqlSync("UPDATE card_offers SET status = 'REJECTED', "
                                        "resolved_at = now() WHERE id = $1",
                                        offerId);
                Json::Value result;
                result["offer_id"] = offerId;
                result["status"] = "REJECTED";
                return result;
            }
            if (action == "counter")
            {
                if (counterPriceXp <= 0 || counterPriceXp > 1000000000LL)
                    throw web::ApiError(400, "INVALID_FIELD",
                                        "counter_price_xp is outside the "
                                        "supported range");
                transaction.execSqlSync("UPDATE card_offers SET status = 'COUNTERED', "
                                        "counter_price_xp = $2, resolved_at = now() WHERE id = $1",
                                        offerId, counterPriceXp);
                auto inserted = transaction.execSqlSync(
                    "INSERT INTO card_offers "
                    "(organization_id, instance_id, buyer_member_id, price_xp, "
                    " offer_type, parent_offer_id) "
                    "VALUES ($1, $2, $3, $4, 'SELLER_COUNTER', $5) "
                    "RETURNING id::text",
                    context.member.organizationId, instanceId, buyerId, counterPriceXp, offerId);
                if (inserted.empty())
                    throw std::runtime_error("counteroffer insert failed");
                const std::string counterId = inserted[0]["id"].as<std::string>();
                completeIdempotentOperation(transaction, context.member.organizationId,
                                            context.member.id, "offer_respond", idempotencyKey,
                                            offerId);
                NotificationService::notify(transaction, context.member.organizationId, buyerId,
                                            "CARD_COUNTEROFFER", "Counteroffer received",
                                            "The seller countered at " +
                                                std::to_string(counterPriceXp) + " XP.",
                                            "card_offer", counterId);
                Json::Value result;
                result["offer_id"] = offerId;
                result["status"] = "COUNTERED";
                result["counter_offer_id"] = counterId;
                return result;
            }

            const auto price = rows[0]["price_xp"].as<std::int64_t>();
            const Json::Value settlement =
                settleSale(transaction, context.member.organizationId, buyerId, ownerId, instanceId,
                           price, "CARD_OFFER", offerId);
            transaction.execSqlSync("UPDATE card_listings SET status = 'CANCELLED' "
                                    "WHERE instance_id = $1 AND status = 'ACTIVE'",
                                    instanceId);
            transaction.execSqlSync("UPDATE card_offers SET status = 'ACCEPTED', "
                                    "resolved_at = now() WHERE id = $1",
                                    offerId);
            transaction.execSqlSync("UPDATE card_offers SET status = 'REJECTED', "
                                    "resolved_at = now() WHERE instance_id = $1 "
                                    "AND status = 'PENDING' AND id <> $2",
                                    instanceId, offerId);
            NotificationService::notify(transaction, context.member.organizationId, buyerId,
                                        "CARD_BOUGHT", "Offer accepted",
                                        "The card was added to your binder for " +
                                            std::to_string(price) + " XP.",
                                        "card_offer", offerId);
            NotificationService::notify(
                transaction, context.member.organizationId, ownerId, "CARD_SOLD", "Offer accepted",
                "Your card sold for " + std::to_string(price) + " XP. You received " +
                    std::to_string(settlement["seller_xp"].as<std::int64_t>()) + " XP.",
                "card_offer", offerId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "offer_respond", idempotencyKey,
                                        offerId);
            Json::Value result;
            result["offer_id"] = offerId;
            result["status"] = "ACCEPTED";
            result["price_xp"] = number(price);
            result["fee_xp"] = settlement["fee_xp"];
            result["seller_xp"] = settlement["seller_xp"];
            return result;
        });
}

Json::Value CardMarketService::proposeSwap(const AuthContext& context,
                                           const std::string& idempotencyKey,
                                           const std::string& offeredInstanceId,
                                           const std::string& requestedInstanceId)
{
    if (!looksLikeId(offeredInstanceId) || !looksLikeId(requestedInstanceId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    if (offeredInstanceId == requestedInstanceId)
        throw web::ApiError(422, "INVALID_SWAP", "A swap needs two different cards");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "card_swap", idempotencyKey);
            if (existing)
            {
                auto stored =
                    transaction.execSqlSync("SELECT offered_instance_id::text AS offered, "
                                            "       requested_instance_id::text AS requested "
                                            "FROM card_swaps WHERE id = $1",
                                            *existing);
                if (stored.empty() || stored[0]["offered"].as<std::string>() != offeredInstanceId ||
                    stored[0]["requested"].as<std::string>() != requestedInstanceId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different swap");
                auto rows = transaction.execSqlSync(swapSelect() + "WHERE w.id = $1", *existing);
                Json::Value result;
                result["swap"] = rows.empty() ? Json::Value::null : swapJson(rows[0]);
                return result;
            }
            LockedInstance offered;
            LockedInstance requested;
            {
                const std::string first = offeredInstanceId < requestedInstanceId
                                              ? offeredInstanceId
                                              : requestedInstanceId;
                const std::string second = offeredInstanceId < requestedInstanceId
                                               ? requestedInstanceId
                                               : offeredInstanceId;
                LockedInstance firstInstance =
                    lockInstance(transaction, context.member.organizationId, first);
                LockedInstance secondInstance =
                    lockInstance(transaction, context.member.organizationId, second);
                offered = firstInstance.id == offeredInstanceId ? firstInstance : secondInstance;
                requested =
                    firstInstance.id == requestedInstanceId ? firstInstance : secondInstance;
            }
            if (offered.ownerId != context.member.id)
                throw web::ApiError(403, "FORBIDDEN", "You do not own the offered card");
            if (requested.ownerId == context.member.id)
                throw web::ApiError(422, "INVALID_SWAP",
                                    "The requested card must belong to another "
                                    "member");
            if (offered.locked || requested.locked)
                throw web::ApiError(409, "CARD_LOCKED", "Both cards must be unlocked");
            auto pending =
                transaction.execSqlSync("SELECT 1 FROM card_swaps WHERE status = 'PENDING' "
                                        "AND (offered_instance_id IN ($1, $2) "
                                        "     OR requested_instance_id IN ($1, $2))",
                                        offeredInstanceId, requestedInstanceId);
            if (!pending.empty())
                throw web::ApiError(409, "SWAP_PENDING",
                                    "One of these cards is already in a pending "
                                    "swap");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO card_swaps "
                "(organization_id, initiator_member_id, recipient_member_id, "
                " offered_instance_id, requested_instance_id) "
                "VALUES ($1, $2, $3, $4, $5) RETURNING id::text",
                context.member.organizationId, context.member.id, requested.ownerId,
                offeredInstanceId, requestedInstanceId);
            if (inserted.empty())
                throw std::runtime_error("swap insert failed");
            const std::string swapId = inserted[0]["id"].as<std::string>();
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "card_swap", idempotencyKey, swapId);
            NotificationService::notify(transaction, context.member.organizationId,
                                        requested.ownerId, "CARD_SWAP", "Swap proposal",
                                        context.member.username + " proposed a direct card swap.",
                                        "card_swap", swapId);
            auto rows = transaction.execSqlSync(swapSelect() + "WHERE w.id = $1", swapId);
            Json::Value result;
            result["swap"] = rows.empty() ? Json::Value::null : swapJson(rows[0]);
            return result;
        });
}

Json::Value CardMarketService::swaps(const AuthContext& context)
{
    auto rows = Database::client().execSqlSync(
        swapSelect() + "WHERE w.organization_id = $1 "
                       "AND (w.initiator_member_id = $2 OR w.recipient_member_id = $2) "
                       "ORDER BY w.created_at DESC LIMIT 100",
        context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(swapJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value CardMarketService::respondSwap(const AuthContext& context,
                                           const std::string& idempotencyKey,
                                           const std::string& swapId, const std::string& action)
{
    if (!looksLikeId(swapId))
        throw web::ApiError(404, "SWAP_NOT_FOUND", "Swap not found");
    if (action != "accept" && action != "reject")
        throw web::ApiError(400, "INVALID_FIELD", "action must be accept or reject");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "swap_respond", idempotencyKey);
            if (existing && *existing != swapId)
                throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                    "The idempotency key was already used for a "
                                    "different swap");
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, initiator_member_id::text AS initiator, "
                "recipient_member_id::text AS recipient, "
                "offered_instance_id::text AS offered, "
                "requested_instance_id::text AS requested, status "
                "FROM card_swaps WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                swapId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SWAP_NOT_FOUND", "Swap not found");
            if (existing)
            {
                Json::Value result;
                result["swap_id"] = swapId;
                result["status"] = rows[0]["status"].as<std::string>();
                return result;
            }
            if (rows[0]["status"].as<std::string>() != "PENDING")
                throw web::ApiError(409, "SWAP_NOT_PENDING", "This swap is no longer pending");
            if (rows[0]["recipient"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN", "Only the recipient may answer this swap");
            if (action == "reject")
            {
                transaction.execSqlSync("UPDATE card_swaps SET status = 'REJECTED', "
                                        "resolved_at = now() WHERE id = $1",
                                        swapId);
                Json::Value result;
                result["swap_id"] = swapId;
                result["status"] = "REJECTED";
                return result;
            }
            const std::string offeredId = rows[0]["offered"].as<std::string>();
            const std::string requestedId = rows[0]["requested"].as<std::string>();
            const std::string initiatorId = rows[0]["initiator"].as<std::string>();
            const std::string recipientId = rows[0]["recipient"].as<std::string>();
            // Deterministic lock order across both cards.
            const std::string first = offeredId < requestedId ? offeredId : requestedId;
            const std::string second = offeredId < requestedId ? requestedId : offeredId;
            LockedInstance firstInstance =
                lockInstance(transaction, context.member.organizationId, first);
            LockedInstance secondInstance =
                lockInstance(transaction, context.member.organizationId, second);
            if (firstInstance.locked || secondInstance.locked)
                throw web::ApiError(409, "CARD_LOCKED", "A card is no longer available");
            if (firstInstance.ownerId != initiatorId && firstInstance.ownerId != recipientId)
                throw web::ApiError(409, "OWNERSHIP_CHANGED", "Ownership changed during the swap");
            const std::string offeredOwner =
                offeredId == first ? firstInstance.ownerId : secondInstance.ownerId;
            const std::string requestedOwner =
                requestedId == first ? firstInstance.ownerId : secondInstance.ownerId;
            if (offeredOwner != initiatorId || requestedOwner != recipientId)
                throw web::ApiError(409, "OWNERSHIP_CHANGED", "Ownership changed during the swap");
            transaction.execSqlSync("UPDATE card_instances SET owner_member_id = $2 WHERE id = $1",
                                    offeredId, recipientId);
            transaction.execSqlSync("UPDATE card_instances SET owner_member_id = $2 WHERE id = $1",
                                    requestedId, initiatorId);
            for (const auto& pair : {std::pair<std::string, std::string>{offeredId, recipientId},
                                     std::pair<std::string, std::string>{requestedId, initiatorId}})
            {
                transaction.execSqlSync("INSERT INTO card_instance_events "
                                        "(organization_id, instance_id, event_type, "
                                        " actor_member_id, counterparty_member_id, note) "
                                        "VALUES ($1, $2, 'TRADED', $3, $4, 'Direct swap')",
                                        context.member.organizationId, pair.first, initiatorId,
                                        pair.second);
            }
            transaction.execSqlSync("UPDATE card_swaps SET status = 'ACCEPTED', "
                                    "resolved_at = now() WHERE id = $1",
                                    swapId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "swap_respond", idempotencyKey, swapId);
            NotificationService::notify(transaction, context.member.organizationId, initiatorId,
                                        "CARD_SWAP", "Swap accepted", "The direct swap completed.",
                                        "card_swap", swapId);
            Json::Value result;
            result["swap_id"] = swapId;
            result["status"] = "ACCEPTED";
            return result;
        });
}

Json::Value CardMarketService::sales(const AuthContext& context, int limit, int offset)
{
    auto rows = Database::client().execSqlSync(
        listingSelect() + "WHERE l.organization_id = $1 AND l.status = 'SOLD' "
                          "AND (l.seller_member_id = $2 OR l.buyer_member_id = $2) "
                          "ORDER BY l.sold_at DESC LIMIT $3::int OFFSET $4::int",
        context.member.organizationId, context.member.id, limit, offset);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(listingJson(row));
    auto totals =
        Database::client().execSqlSync("SELECT count(*) AS total FROM card_listings "
                                        "WHERE organization_id = $1 AND status = 'SOLD' "
                                        "AND (seller_member_id = $2 OR buyer_member_id = $2)",
                                        context.member.organizationId, context.member.id);
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

} // namespace dcms::application
