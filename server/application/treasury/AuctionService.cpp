#include "application/treasury/AuctionService.h"

#include <drogon/drogon.h>
#include <drogon/orm/DbClient.h>
#include <drogon/orm/Exception.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <optional>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>

#include "application/ledger/LedgerService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

constexpr std::int64_t kMaximumAmount = 100000000000LL;

const std::set<std::string> kAuctionStatuses = {
    "OPEN", "CLOSED", "PENDING_RECEIPT", "COMPLETED", "FAILED", "CANCELLED"};

struct AuctionState
{
    std::string id;
    std::string assetId;
    std::string sellerId;
    std::string creatorId;
    std::string status;
    std::string winnerId;
    std::string winningEscrowId;
    std::string endsAt;
    std::int64_t reservePrice{0};
    std::int64_t minIncrement{0};
    std::int64_t winningBid{0};
    bool acceptingBids{false};
    bool ended{false};
};

struct BidState
{
    std::string id;
    std::string bidderId;
    std::string escrowId;
    std::int64_t amount{0};
};

struct EscrowState
{
    std::string id;
    std::string buyerId;
    std::string sellerId;
    std::string status;
    std::int64_t amount{0};
};

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

bool isBlank(const std::string& value)
{
    for (const unsigned char character : value)
    {
        if (!std::isspace(character))
            return false;
    }
    return true;
}

void requireText(const std::string& value,
                 const std::string& field,
                 std::size_t maximumLength)
{
    if (isBlank(value))
        throw web::ApiError(400, "INVALID_FIELD", field + " may not be empty");
    if (value.size() > maximumLength)
        throw web::ApiError(400, "INVALID_FIELD", field + " is too long");
}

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
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (value[index] != '-')
                return false;
            continue;
        }
        if (!std::isxdigit(static_cast<unsigned char>(value[index])))
            return false;
    }
    return true;
}

void requireAuctionId(const std::string& auctionId)
{
    if (!isUuid(auctionId))
        throw web::ApiError(404, "NOT_FOUND", "Auction not found");
}

void requireAssetId(const std::string& assetId)
{
    if (!isUuid(assetId))
        throw web::ApiError(404, "NOT_FOUND", "Asset not found");
}

std::int64_t referenceCentsPerDc(infrastructure::Transaction& transaction,
                                 const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT COALESCE("
        "  (SELECT round(dcpi_usd_cents_per_dc)::bigint "
        "     FROM index_snapshots "
        "    WHERE organization_id = $1 AND stale = false "
        "      AND dcpi_usd_cents_per_dc IS NOT NULL "
        "    ORDER BY computed_at DESC LIMIT 1), "
        "  (SELECT opening_reference_usd_cents_per_dc "
        "     FROM organization_settings WHERE organization_id = $1), 0"
        ") AS reference",
        organizationId);
    const std::int64_t reference =
        rows.empty() ? 0 : rows[0]["reference"].as<std::int64_t>();
    if (reference <= 0)
        throw web::ApiError(
            422,
            "REFERENCE_PRICE_UNAVAILABLE",
            "No verified index snapshot or DMC opening reference is available");
    return reference;
}

bool looksLikeIsoTimestamp(const std::string& value)
{
    static const std::regex pattern(
        R"(^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}(:\d{2}(\.\d{1,9})?)?(Z|[+-]\d{2}:\d{2})$)",
        std::regex::icase);
    return std::regex_match(value, pattern);
}

Json::Value auctionJson(const drogon::orm::Row& row)
{
    Json::Value auction;
    auction["id"] = row["id"].as<std::string>();
    auction["asset_id"] = row["asset_id"].as<std::string>();
    auction["asset_name"] = row["asset_name"].as<std::string>();
    auction["asset_category"] = row["asset_category"].as<std::string>();
    auction["reserve_price"] =
        number(row["reserve_price"].as<std::int64_t>());
    auction["min_increment"] =
        number(row["min_increment"].as<std::int64_t>());
    auction["starts_at"] = row["starts_at"].as<std::string>();
    auction["ends_at"] = row["ends_at"].as<std::string>();
    auction["status"] = row["status"].as<std::string>();
    auction["winner_username"] = row["winner_username"].as<std::string>();
    auction["winning_bid"] = row["winning_bid"].isNull()
                                 ? Json::Value::null
                                 : number(row["winning_bid"].as<std::int64_t>());
    auction["bid_count"] = number(row["bid_count"].as<std::int64_t>());
    auction["highest_bid"] = number(row["highest_bid"].as<std::int64_t>());
    auction["created_at"] = row["created_at"].as<std::string>();
    return auction;
}

std::string auctionSelectSql()
{
    return "SELECT a.id::text, a.asset_id::text, ast.name AS asset_name, "
           "ast.category AS asset_category, a.reserve_price, a.min_increment, " +
           web::sqlUtc("a.starts_at") +
           " AS starts_at, " + web::sqlUtc("a.ends_at") +
           " AS ends_at, a.status, COALESCE(w.username, '') AS winner_username, "
           "a.winning_bid, "
           "(SELECT count(*)::bigint FROM auction_bids b "
           " WHERE b.auction_id = a.id AND b.organization_id = a.organization_id) "
           "  AS bid_count, "
           "COALESCE((SELECT max(b.amount) FROM auction_bids b "
           " WHERE b.auction_id = a.id AND b.organization_id = a.organization_id), 0) "
           "  AS highest_bid, " +
           web::sqlUtc("a.created_at") +
           " AS created_at "
           "FROM auctions a "
           "JOIN assets ast ON ast.id = a.asset_id "
           "LEFT JOIN members w ON w.id = a.winner_member_id ";
}

AuctionState loadAuctionForUpdate(infrastructure::Transaction& transaction,
                                  const std::string& organizationId,
                                  const std::string& auctionId)
{
    requireAuctionId(auctionId);
    auto rows = transaction.execSqlSync(
        "SELECT id::text, asset_id::text, "
        "COALESCE(seller_member_id::text, '') AS seller_member_id, "
        "created_by::text AS creator_id, "
        "COALESCE(winner_member_id::text, '') AS winner_member_id, "
        "COALESCE(winning_escrow_id::text, '') AS winning_escrow_id, "
        "COALESCE(winning_bid, 0) AS winning_bid, "
        "reserve_price, min_increment, status, "
        "(ends_at > now()) AS accepting_bids, "
        "(now() >= ends_at) AS ended, " +
            web::sqlUtc("ends_at") +
            " AS ends_at FROM auctions "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        auctionId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "NOT_FOUND", "Auction not found");

    const auto& row = rows[0];
    AuctionState state;
    state.id = row["id"].as<std::string>();
    state.assetId = row["asset_id"].as<std::string>();
    state.sellerId = row["seller_member_id"].as<std::string>();
    state.creatorId = row["creator_id"].as<std::string>();
    state.winnerId = row["winner_member_id"].as<std::string>();
    state.winningEscrowId = row["winning_escrow_id"].as<std::string>();
    state.winningBid = row["winning_bid"].as<std::int64_t>();
    state.reservePrice = row["reserve_price"].as<std::int64_t>();
    state.minIncrement = row["min_increment"].as<std::int64_t>();
    state.status = row["status"].as<std::string>();
    state.acceptingBids = row["accepting_bids"].as<bool>();
    state.ended = row["ended"].as<bool>();
    state.endsAt = row["ends_at"].as<std::string>();
    return state;
}

std::optional<BidState> loadActiveBid(infrastructure::Transaction& transaction,
                                      const std::string& organizationId,
                                      const std::string& auctionId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text, bidder_id::text, escrow_id::text, amount "
        "FROM auction_bids WHERE auction_id = $1 AND organization_id = $2 "
        "AND status = 'ACTIVE' ORDER BY amount DESC, created_at ASC "
        "LIMIT 1 FOR UPDATE",
        auctionId,
        organizationId);
    if (rows.empty())
        return std::nullopt;

    BidState bid;
    bid.id = rows[0]["id"].as<std::string>();
    bid.bidderId = rows[0]["bidder_id"].as<std::string>();
    bid.escrowId = rows[0]["escrow_id"].as<std::string>();
    bid.amount = rows[0]["amount"].as<std::int64_t>();
    return bid;
}

EscrowState loadEscrowForUpdate(infrastructure::Transaction& transaction,
                                const std::string& organizationId,
                                const std::string& escrowId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text, buyer_id::text, "
        "COALESCE(seller_id::text, '') AS seller_id, amount, status "
        "FROM escrows WHERE id = $1 AND organization_id = $2 FOR UPDATE",
        escrowId,
        organizationId);
    if (rows.empty())
        throw std::runtime_error("escrow not found");

    EscrowState escrow;
    escrow.id = rows[0]["id"].as<std::string>();
    escrow.buyerId = rows[0]["buyer_id"].as<std::string>();
    escrow.sellerId = rows[0]["seller_id"].as<std::string>();
    escrow.amount = rows[0]["amount"].as<std::int64_t>();
    escrow.status = rows[0]["status"].as<std::string>();
    return escrow;
}

std::string requireMemberWallet(infrastructure::Transaction& transaction,
                                const std::string& organizationId,
                                const std::string& memberId,
                                const char* errorCode)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text FROM wallets "
        "WHERE organization_id = $1 AND owner_member_id = $2 AND kind = 'MEMBER'",
        organizationId,
        memberId);
    if (rows.empty())
        throw web::ApiError(422, errorCode, "Member wallet not found");
    return rows[0]["id"].as<std::string>();
}

std::string treasuryMemberId(infrastructure::Transaction& transaction,
                             const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text FROM members "
        "WHERE organization_id = $1 AND username = '__treasury__' "
        "AND is_system = true",
        organizationId);
    if (rows.empty())
        throw std::runtime_error("treasury system member not found");
    return rows[0]["id"].as<std::string>();
}

void settleEscrow(infrastructure::Transaction& transaction,
                  const std::string& organizationId,
                  const std::string& escrowId,
                  const EscrowState& escrow,
                  const std::string& treasuryWallet,
                  const std::string& escrowWallet,
                  const std::string& actorId,
                  const std::string& auctionId,
                  const std::string& description)
{
    postLedgerTransaction(
        transaction,
        {organizationId,
         "AUCTION_SETTLEMENT",
         description,
         "auction",
         auctionId,
         actorId,
         {{escrowWallet, -escrow.amount}, {treasuryWallet, escrow.amount}}});
    transaction.execSqlSync(
        "UPDATE escrows SET status = 'RELEASED', settled_at = now() "
        "WHERE id = $1 AND organization_id = $2 AND status = 'HELD'",
        escrowId,
        organizationId);
}

void refundEscrow(infrastructure::Transaction& transaction,
                  const std::string& organizationId,
                  const EscrowState& escrow,
                  const std::string& recipientWallet,
                  const std::string& escrowWallet,
                  const std::string& actorId,
                  const std::string& referenceType,
                  const std::string& referenceId,
                  const std::string& description)
{
    postLedgerTransaction(
        transaction,
        {organizationId,
         "AUCTION_REFUND",
         description,
         referenceType,
         referenceId,
         actorId,
         {{escrowWallet, -escrow.amount}, {recipientWallet, escrow.amount}}});
    transaction.execSqlSync(
        "UPDATE escrows SET status = 'REFUNDED', settled_at = now() "
        "WHERE id = $1 AND organization_id = $2 AND status = 'HELD'",
        escrow.id,
        organizationId);
}

}  // namespace

Json::Value listAuctions(const AuthContext& context,
                         const std::string& status,
                         int limit,
                         int offset)
{
    if (!status.empty() && kAuctionStatuses.count(status) == 0)
        throw web::ApiError(400, "INVALID_FIELD",
                            "status is not a recognised auction status");

    const std::string organizationId = context.member.organizationId;
    auto& client = infrastructure::Database::client();

    auto totals = client.execSqlSync(
        "SELECT count(*)::bigint AS total FROM auctions "
        "WHERE organization_id = $1 AND ($2 = '' OR status = $2)",
        organizationId,
        status);

    auto rows = client.execSqlSync(
        auctionSelectSql() +
            "WHERE a.organization_id = $1 AND ($2 = '' OR a.status = $2) "
            "ORDER BY a.ends_at ASC, a.created_at DESC LIMIT $3::int OFFSET $4::int",
        organizationId,
        status,
        limit,
        offset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(auctionJson(row));

    Json::Value response;
    response["items"] = items;
    response["total"] = number(totals[0]["total"].as<std::int64_t>());
    response["limit"] = limit;
    response["offset"] = offset;
    return response;
}

Json::Value getAuction(const AuthContext& context,
                       const std::string& auctionId)
{
    requireAuctionId(auctionId);
    const std::string organizationId = context.member.organizationId;
    auto& client = infrastructure::Database::client();

    auto rows = client.execSqlSync(
        auctionSelectSql() +
            "WHERE a.id = $1 AND a.organization_id = $2",
        auctionId,
        organizationId);
    if (rows.empty())
        throw web::ApiError(404, "NOT_FOUND", "Auction not found");

    auto assetRows = client.execSqlSync(
        "SELECT id::text, name, description, category, condition_grade, quantity, "
        "ownership_status, status, fair_market_value_usd_cents, "
        "liquidation_value_usd_cents FROM assets "
        "WHERE id = $1 AND organization_id = $2",
        rows[0]["asset_id"].as<std::string>(),
        organizationId);

    Json::Value asset;
    if (!assetRows.empty())
    {
        const auto& row = assetRows[0];
        asset["id"] = row["id"].as<std::string>();
        asset["name"] = row["name"].as<std::string>();
        asset["description"] = row["description"].as<std::string>();
        asset["category"] = row["category"].as<std::string>();
        asset["condition_grade"] = row["condition_grade"].as<std::string>();
        asset["quantity"] = number(row["quantity"].as<std::int64_t>());
        asset["ownership_status"] = row["ownership_status"].as<std::string>();
        asset["status"] = row["status"].as<std::string>();
        asset["fair_market_value_usd_cents"] =
            number(row["fair_market_value_usd_cents"].as<std::int64_t>());
        asset["liquidation_value_usd_cents"] =
            number(row["liquidation_value_usd_cents"].as<std::int64_t>());
    }

    auto bidRows = client.execSqlSync(
        "SELECT b.id::text, b.bidder_id::text, COALESCE(m.username, '') "
        "  AS bidder_username, b.amount, b.status, " +
            web::sqlUtc("b.created_at") +
            " AS created_at FROM auction_bids b "
            "LEFT JOIN members m ON m.id = b.bidder_id "
            "WHERE b.auction_id = $1 AND b.organization_id = $2 "
            "ORDER BY b.amount DESC, b.created_at ASC",
        auctionId,
        organizationId);

    Json::Value bids(Json::arrayValue);
    for (const auto& row : bidRows)
    {
        Json::Value bid;
        bid["id"] = row["id"].as<std::string>();
        bid["bidder_id"] = row["bidder_id"].as<std::string>();
        bid["bidder_username"] = row["bidder_username"].as<std::string>();
        bid["amount"] = number(row["amount"].as<std::int64_t>());
        bid["status"] = row["status"].as<std::string>();
        bid["created_at"] = row["created_at"].as<std::string>();
        bids.append(bid);
    }

    Json::Value response;
    response["auction"] = auctionJson(rows[0]);
    response["asset"] = asset;
    response["bids"] = bids;
    return response;
}

Json::Value createAuction(const AuthContext& context,
                          const AuctionCreateInput& input,
                          const std::string& idempotencyKey)
{
    requireAssetId(input.assetId);
    if (input.reservePrice <= 0 || input.reservePrice > kMaximumAmount)
        throw web::ApiError(400, "INVALID_FIELD",
                            "reserve_price is outside the supported range");
    if (input.minIncrement <= 0 || input.minIncrement > kMaximumAmount)
        throw web::ApiError(400, "INVALID_FIELD",
                            "min_increment is outside the supported range");
    requireText(input.endsAt, "ends_at", 64);
    if (!looksLikeIsoTimestamp(input.endsAt))
        throw web::ApiError(
            400, "INVALID_FIELD",
            "ends_at must be an ISO 8601 timestamp with a timezone");

    const std::string organizationId = context.member.organizationId;

    web::requireRole(context, "DMC_MEMBER");
    web::requireVerifiedMfa(context);

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const auto existing = beginIdempotentOperation(
            tx,
            organizationId,
            context.member.id,
            "auction.create",
            idempotencyKey);
        if (existing)
        {
            auto replay = tx.execSqlSync(
                auctionSelectSql() +
                    "WHERE a.id = $1 AND a.organization_id = $2",
                *existing,
                organizationId);
            if (replay.empty())
                throw web::ApiError(409,
                                    "IDEMPOTENCY_KEY_REUSED",
                                    "The idempotency key belongs to another auction");
            Json::Value response;
            response["auction"] = auctionJson(replay[0]);
            response["idempotent_replay"] = true;
            return response;
        }
        auto assets = tx.execSqlSync(
            "SELECT ownership_status, status, quantity, "
            "       liquidation_value_usd_cents, fair_market_value_usd_cents "
            "FROM assets "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            input.assetId,
            organizationId);
        if (assets.empty())
            throw web::ApiError(404, "NOT_FOUND", "Asset not found");
        if (assets[0]["ownership_status"].as<std::string>() != "CLUB" ||
            assets[0]["status"].as<std::string>() != "IN_INVENTORY" ||
            assets[0]["quantity"].as<std::int64_t>() != 1)
            throw web::ApiError(
                409,
                "ASSET_NOT_AUCTIONABLE",
                "Only single-quantity club-owned inventory can be auctioned");

        const std::int64_t liquidation =
            assets[0]["liquidation_value_usd_cents"].as<std::int64_t>();
        const std::int64_t reference = referenceCentsPerDc(tx, organizationId);
        const std::int64_t minimumReserve =
            std::max<std::int64_t>(1, (liquidation * 100 + reference - 1) /
                                          reference);
        if (input.reservePrice < minimumReserve)
            throw web::ApiError(
                422,
                "RESERVE_BELOW_LIQUIDATION",
                "reserve_price must be at least the recorded liquidation value "
                "expressed in DC");

        auto treasuryRows = tx.execSqlSync(
            "SELECT id::text AS id FROM members "
            "WHERE organization_id = $1 AND username = '__treasury__' "
            "AND is_system = true",
            organizationId);
        if (treasuryRows.empty())
            throw web::ApiError(409, "TREASURY_NOT_CONFIGURED",
                                "The treasury member is not configured");
        const std::string treasuryId =
            treasuryRows[0]["id"].as<std::string>();

        auto activeAuctions = tx.execSqlSync(
            "SELECT id::text FROM auctions "
            "WHERE organization_id = $1 AND asset_id = $2 "
            "AND status IN ('OPEN', 'PENDING_RECEIPT') LIMIT 1",
            organizationId,
            input.assetId);
        if (!activeAuctions.empty())
            throw web::ApiError(409,
                                "ASSET_ALREADY_AUCTIONED",
                                "The asset already has an active auction");

        const bool acceptableTiming = [&]() {
            try
            {
                auto timing = tx.execSqlSync(
                    "SELECT ($1::timestamptz > now() + interval '5 minutes') "
                    "  AS acceptable",
                    input.endsAt);
                return !timing.empty() &&
                       timing[0]["acceptable"].as<bool>();
            }
            catch (const drogon::orm::DrogonDbException&)
            {
                throw web::ApiError(400,
                                    "INVALID_FIELD",
                                    "ends_at is not a valid timestamp");
            }
        }();
        if (!acceptableTiming)
            throw web::ApiError(
                422, "AUCTION_END_TOO_SOON",
                "ends_at must be at least five minutes in the future");

        auto inserted = tx.execSqlSync(
            "INSERT INTO auctions "
            "(organization_id, asset_id, seller_member_id, reserve_price, "
            " min_increment, starts_at, ends_at, status, created_by) "
            "VALUES ($1, $2, $3, $4, $5, now(), $6::timestamptz, 'OPEN', $7) "
            "RETURNING id::text",
            organizationId,
            input.assetId,
            treasuryId,
            input.reservePrice,
            input.minIncrement,
            input.endsAt,
            context.member.id);
        const std::string auctionId = inserted[0]["id"].as<std::string>();
        completeIdempotentOperation(tx,
                                    organizationId,
                                    context.member.id,
                                    "auction.create",
                                    idempotencyKey,
                                    auctionId);

        tx.execSqlSync(
            "UPDATE assets SET status = 'AUCTIONED' "
            "WHERE id = $1 AND organization_id = $2",
            input.assetId,
            organizationId);

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["asset_id"] = input.assetId;
        payload["reserve_price"] = number(input.reservePrice);
        payload["min_increment"] = number(input.minIncrement);
        payload["ends_at"] = input.endsAt;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_OPENED",
                                         "auction",
                                         auctionId,
                                         payload);

        auto created = tx.execSqlSync(
            auctionSelectSql() +
                "WHERE a.id = $1 AND a.organization_id = $2",
            auctionId,
            organizationId);

        Json::Value response;
        response["auction"] = auctionJson(created[0]);
        return response;
    });
}

Json::Value placeBid(const AuthContext& context,
                     const std::string& auctionId,
                     std::int64_t amount,
                     const std::string& idempotencyKey)
{
    requireAuctionId(auctionId);
    if (amount <= 0 || amount > kMaximumAmount)
        throw web::ApiError(400, "INVALID_FIELD",
                            "amount is outside the supported range");
    if (idempotencyKey.size() < 8 || idempotencyKey.size() > 128)
        throw web::ApiError(400, "IDEMPOTENCY_KEY_REQUIRED",
                            "A valid Idempotency-Key header is required");

    const std::string organizationId = context.member.organizationId;
    constexpr const char* kScope = "auction.bid";

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const auto existing = beginIdempotentOperation(tx,
                                                       organizationId,
                                                       context.member.id,
                                                       kScope,
                                                       idempotencyKey);
        if (existing)
        {
            auto replay = tx.execSqlSync(
                "SELECT b.id::text, b.bidder_id::text, b.escrow_id::text, "
                "b.amount, b.status, " +
                    web::sqlUtc("b.created_at") +
                    " AS created_at, "
                    "(SELECT COALESCE(max(amount), 0) FROM auction_bids "
                    " WHERE auction_id = b.auction_id "
                    " AND organization_id = b.organization_id) AS highest_bid "
                    "FROM auction_bids b WHERE b.id = $1 AND b.organization_id = $2 "
                    "AND b.auction_id = $3",
                *existing,
                organizationId,
                auctionId);
            if (replay.empty())
                throw web::ApiError(409,
                                    "IDEMPOTENCY_KEY_REUSED",
                                    "The idempotency key belongs to another bid");
            Json::Value bid;
            bid["id"] = replay[0]["id"].as<std::string>();
            bid["bidder_id"] = replay[0]["bidder_id"].as<std::string>();
            bid["escrow_id"] = replay[0]["escrow_id"].as<std::string>();
            bid["amount"] = number(replay[0]["amount"].as<std::int64_t>());
            bid["status"] = replay[0]["status"].as<std::string>();
            bid["created_at"] = replay[0]["created_at"].as<std::string>();
            Json::Value response;
            response["bid"] = bid;
            response["highest_bid"] =
                number(replay[0]["highest_bid"].as<std::int64_t>());
            return response;
        }

        const AuctionState auction =
            loadAuctionForUpdate(tx, organizationId, auctionId);
        if (auction.status != "OPEN")
            throw web::ApiError(409, "AUCTION_NOT_OPEN",
                                "The auction is not open for bids");
        if (!auction.acceptingBids || auction.ended)
            throw web::ApiError(409, "AUCTION_ENDED",
                                "The auction bidding period has ended");

        if (context.member.username == "__treasury__")
            throw web::ApiError(403, "SYSTEM_BIDDER_FORBIDDEN",
                                "System members cannot bid");

        auto bidder = tx.execSqlSync(
            "SELECT is_system, username FROM members "
            "WHERE id = $1 AND organization_id = $2",
            context.member.id,
            organizationId);
        if (bidder.empty())
            throw web::ApiError(403, "FORBIDDEN", "Bidder is not a member");
        if (bidder[0]["is_system"].as<bool>() ||
            bidder[0]["username"].as<std::string>() == "__treasury__")
            throw web::ApiError(403, "SYSTEM_BIDDER_FORBIDDEN",
                                "System members cannot bid");
        if (!auction.sellerId.empty() &&
            auction.sellerId == context.member.id)
            throw web::ApiError(403, "SELLER_CANNOT_BID",
                                "The seller cannot bid on their own auction");
        if (auction.creatorId == context.member.id)
            throw web::ApiError(
                403,
                "AUCTION_CREATOR_CANNOT_BID",
                "The member who created the auction may not bid on it");

        const std::string bidderWallet =
            requireMemberWallet(tx,
                                organizationId,
                                context.member.id,
                                "BIDDER_WALLET_REQUIRED");
        const std::string escrowWallet =
            systemWalletId(tx, organizationId, "ESCROW");

        const auto previous =
            loadActiveBid(tx, organizationId, auctionId);
        if (amount < auction.reservePrice)
            throw web::ApiError(422, "BID_BELOW_RESERVE",
                                "The bid is below the reserve price");
        if (previous && amount - previous->amount < auction.minIncrement)
            throw web::ApiError(422,
                                "BID_INCREMENT_TOO_SMALL",
                                "The bid does not meet the minimum increment");

        if (previous)
        {
            tx.execSqlSync(
                "UPDATE auction_bids SET status = 'OUTBID' WHERE id = $1",
                previous->id);
            const EscrowState previousEscrow = loadEscrowForUpdate(
                tx, organizationId, previous->escrowId);
            if (previousEscrow.status != "HELD" ||
                previousEscrow.buyerId != previous->bidderId ||
                previousEscrow.amount != previous->amount)
                throw std::runtime_error("previous bid escrow is inconsistent");
            const std::string previousWallet =
                requireMemberWallet(tx,
                                    organizationId,
                                    previous->bidderId,
                                    "BIDDER_WALLET_REQUIRED");
            refundEscrow(tx,
                         organizationId,
                         previousEscrow,
                         previousWallet,
                         escrowWallet,
                         context.member.id,
                         "auction",
                         auctionId,
                         "Outbid refund for auction " + auctionId);
        }

        auto escrow = tx.execSqlSync(
            "INSERT INTO escrows "
            "(organization_id, kind, buyer_id, seller_id, amount, status, "
            " reference_type, reference_id) "
            "VALUES ($1, 'AUCTION', $2, NULL, $3, 'HELD', 'auction', $4) "
            "RETURNING id::text",
            organizationId,
            context.member.id,
            amount,
            auctionId);
        const std::string escrowId = escrow[0]["id"].as<std::string>();

        postLedgerTransaction(
            tx,
            {organizationId,
             "ESCROW_HOLD",
             "Auction bid escrow for " + auctionId,
             "escrow",
             escrowId,
             context.member.id,
             {{bidderWallet, -amount}, {escrowWallet, amount}}});

        auto bid = tx.execSqlSync(
            "INSERT INTO auction_bids "
            "(organization_id, auction_id, bidder_id, amount, status, escrow_id) "
            "VALUES ($1, $2, $3, $4, 'ACTIVE', $5) "
            "RETURNING id::text, " +
                web::sqlUtc("created_at") + " AS created_at",
            organizationId,
            auctionId,
            context.member.id,
            amount,
            escrowId);
        const std::string bidId = bid[0]["id"].as<std::string>();

        completeIdempotentOperation(tx,
                                    organizationId,
                                    context.member.id,
                                    kScope,
                                    idempotencyKey,
                                    bidId);

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["bid_id"] = bidId;
        payload["bidder_id"] = context.member.id;
        payload["amount"] = number(amount);
        payload["escrow_id"] = escrowId;
        if (previous)
        {
            payload["previous_bid_id"] = previous->id;
            payload["previous_bidder_id"] = previous->bidderId;
            payload["previous_amount"] = number(previous->amount);
        }
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_BID_PLACED",
                                         "auction",
                                         auctionId,
                                         payload);

        Json::Value bidJson;
        bidJson["id"] = bidId;
        bidJson["bidder_id"] = context.member.id;
        bidJson["bidder_username"] = context.member.username;
        bidJson["amount"] = number(amount);
        bidJson["status"] = "ACTIVE";
        bidJson["escrow_id"] = escrowId;
        bidJson["created_at"] = bid[0]["created_at"].as<std::string>();

        Json::Value response;
        response["bid"] = bidJson;
        response["highest_bid"] = number(amount);
        return response;
    });
}

Json::Value closeAuction(const AuthContext& context,
                         const std::string& auctionId)
{    const std::string organizationId = context.member.organizationId;

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const AuctionState auction =
            loadAuctionForUpdate(tx, organizationId, auctionId);
        if (auction.status != "OPEN")
            throw web::ApiError(409, "AUCTION_NOT_OPEN",
                                "The auction is not open");
        if (!auction.ended)
            throw web::ApiError(422, "AUCTION_NOT_ENDED",
                                "The auction has not reached ends_at");

        const auto winner = loadActiveBid(tx, organizationId, auctionId);
        if (!winner)
        {
            tx.execSqlSync(
                "UPDATE auctions SET status = 'FAILED' "
                "WHERE id = $1 AND organization_id = $2",
                auctionId,
                organizationId);
            tx.execSqlSync(
                "UPDATE assets SET status = 'IN_INVENTORY', "
                "ownership_status = 'CLUB', owner_member_id = NULL "
                "WHERE id = $1 AND organization_id = $2",
                auction.assetId,
                organizationId);

            Json::Value payload;
            payload["auction_id"] = auctionId;
            payload["asset_id"] = auction.assetId;
            payload["reason"] = "NO_BIDS";
            infrastructure::appendAuditEvent(tx,
                                             organizationId,
                                             context.member.id,
                                             "AUCTION_FAILED",
                                             "auction",
                                             auctionId,
                                             payload);

            Json::Value response;
            response["auction_id"] = auctionId;
            response["status"] = "FAILED";
            return response;
        }

        tx.execSqlSync(
            "UPDATE auctions SET status = 'PENDING_RECEIPT', "
            "winner_member_id = $3, winning_bid = $4, winning_escrow_id = $5 "
            "WHERE id = $1 AND organization_id = $2",
            auctionId,
            organizationId,
            winner->bidderId,
            winner->amount,
            winner->escrowId);
        tx.execSqlSync(
            "UPDATE auction_bids SET status = 'WINNING' WHERE id = $1",
            winner->id);
        tx.execSqlSync(
            "UPDATE assets SET ownership_status = 'PENDING_TRANSFER' "
            "WHERE id = $1 AND organization_id = $2",
            auction.assetId,
            organizationId);

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["asset_id"] = auction.assetId;
        payload["winner_member_id"] = winner->bidderId;
        payload["winning_bid"] = number(winner->amount);
        payload["winning_escrow_id"] = winner->escrowId;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_CLOSED",
                                         "auction",
                                         auctionId,
                                         payload);

        Json::Value response;
        response["auction_id"] = auctionId;
        response["status"] = "PENDING_RECEIPT";
        response["winner_member_id"] = winner->bidderId;
        response["winning_bid"] = number(winner->amount);
        return response;
    });
}

void closeExpiredAuctions()
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT id::text AS id, organization_id::text AS organization_id, "
        "created_by::text AS created_by "
        "FROM auctions WHERE status = 'OPEN' AND ends_at <= now() "
        "ORDER BY ends_at ASC LIMIT 50");
    for (const auto& row : rows)
    {
        AuthContext context;
        context.member.organizationId = row["organization_id"].as<std::string>();
        context.member.id = row["created_by"].as<std::string>();
        try
        {
            closeAuction(context, row["id"].as<std::string>());
        }
        catch (const std::exception& error)
        {
            LOG_WARN << "automatic auction close failed: " << error.what();
        }
    }
}

Json::Value confirmReceipt(const AuthContext& context,
                           const std::string& auctionId)
{
    const std::string organizationId = context.member.organizationId;

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const AuctionState auction =
            loadAuctionForUpdate(tx, organizationId, auctionId);
        if (auction.status != "PENDING_RECEIPT")
            throw web::ApiError(409, "AUCTION_NOT_PENDING_RECEIPT",
                                "The auction is not awaiting receipt");
        if (auction.winnerId != context.member.id)
            throw web::ApiError(403, "FORBIDDEN",
                                "Only the winning bidder can confirm receipt");
        if (auction.winningEscrowId.empty())
            throw std::runtime_error("winning escrow is missing");

        auto openDisputes = tx.execSqlSync(
            "SELECT id::text FROM dispute_cases "
            "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' "
            "LIMIT 1",
            organizationId,
            auction.winningEscrowId);
        if (!openDisputes.empty())
            throw web::ApiError(409, "DISPUTE_OPEN",
                                "Resolve the open dispute before confirming");

        const EscrowState escrow = loadEscrowForUpdate(
            tx, organizationId, auction.winningEscrowId);
        if (escrow.status != "HELD" || escrow.amount != auction.winningBid ||
            escrow.buyerId != auction.winnerId)
            throw std::runtime_error("winning escrow is inconsistent");

        const std::string escrowWallet =
            systemWalletId(tx, organizationId, "ESCROW");
        const std::string treasuryWallet =
            systemWalletId(tx, organizationId, "TREASURY");
        settleEscrow(tx,
                     organizationId,
                     auction.winningEscrowId,
                     escrow,
                     treasuryWallet,
                     escrowWallet,
                     context.member.id,
                     auctionId,
                     "Auction settlement for " + auctionId);

        tx.execSqlSync(
            "UPDATE assets SET owner_member_id = $3, "
            "ownership_status = 'MEMBER', status = 'MEMBER_OWNED' "
            "WHERE id = $1 AND organization_id = $2",
            auction.assetId,
            organizationId,
            context.member.id);
        tx.execSqlSync(
            "UPDATE auctions SET status = 'COMPLETED' "
            "WHERE id = $1 AND organization_id = $2",
            auctionId,
            organizationId);
        tx.execSqlSync(
            "UPDATE auction_bids SET status = 'WINNING' "
            "WHERE auction_id = $1 AND organization_id = $2 "
            "AND status IN ('ACTIVE', 'WINNING')",
            auctionId,
            organizationId);

        tx.execSqlSync(
            "INSERT INTO inventory_movements "
            "(organization_id, asset_id, from_owner_member_id, "
            " to_owner_member_id, movement_type, notes) "
            "VALUES ($1, $2, $3, $4, 'AUCTION_SALE', $5)",
            organizationId,
            auction.assetId,
            treasuryMemberId(tx, organizationId),
            context.member.id,
            "Auction settled in DC; physical transfer confirmed by winner");

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["asset_id"] = auction.assetId;
        payload["winner_member_id"] = context.member.id;
        payload["amount"] = number(auction.winningBid);
        payload["escrow_id"] = auction.winningEscrowId;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_SETTLED",
                                         "auction",
                                         auctionId,
                                         payload);

        Json::Value response;
        response["auction_id"] = auctionId;
        response["status"] = "COMPLETED";
        response["asset_id"] = auction.assetId;
        return response;
    });
}

Json::Value openDispute(const AuthContext& context,
                        const std::string& auctionId,
                        const std::string& reason)
{
    requireText(reason, "reason", 4000);
    const std::string organizationId = context.member.organizationId;

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const AuctionState auction =
            loadAuctionForUpdate(tx, organizationId, auctionId);
        if (auction.status != "PENDING_RECEIPT")
            throw web::ApiError(409, "AUCTION_NOT_PENDING_RECEIPT",
                                "The auction is not awaiting receipt");
        if (auction.winnerId != context.member.id)
            throw web::ApiError(403, "FORBIDDEN",
                                "Only the winning bidder can open a dispute");
        if (auction.winningEscrowId.empty())
            throw std::runtime_error("winning escrow is missing");

        auto existing = tx.execSqlSync(
            "SELECT id::text FROM dispute_cases "
            "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' "
            "FOR UPDATE",
            organizationId,
            auction.winningEscrowId);
        if (!existing.empty())
            throw web::ApiError(409, "DISPUTE_ALREADY_OPEN",
                                "An open dispute already exists");

        auto inserted = tx.execSqlSync(
            "INSERT INTO dispute_cases "
            "(organization_id, escrow_id, opened_by, reason, status) "
            "VALUES ($1, $2, $3, $4, 'OPEN') RETURNING id::text",
            organizationId,
            auction.winningEscrowId,
            context.member.id,
            reason);
        const std::string disputeId = inserted[0]["id"].as<std::string>();

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["dispute_id"] = disputeId;
        payload["escrow_id"] = auction.winningEscrowId;
        payload["reason"] = reason;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_DISPUTED",
                                         "auction",
                                         auctionId,
                                         payload);

        Json::Value dispute;
        dispute["id"] = disputeId;
        dispute["status"] = "OPEN";
        dispute["escrow_id"] = auction.winningEscrowId;

        Json::Value response;
        response["auction_id"] = auctionId;
        response["dispute"] = dispute;
        return response;
    });
}

Json::Value resolveDispute(const AuthContext& context,
                           const std::string& auctionId,
                           const std::string& resolution,
                           const std::string& notes)
{
    if (resolution != "RESOLVED_BUYER" &&
        resolution != "RESOLVED_SELLER")
        throw web::ApiError(400, "INVALID_FIELD",
                            "resolution must be RESOLVED_BUYER or RESOLVED_SELLER");
    requireText(notes, "notes", 4000);

    const std::string organizationId = context.member.organizationId;

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const AuctionState auction =
            loadAuctionForUpdate(tx, organizationId, auctionId);
        if (auction.status != "PENDING_RECEIPT")
            throw web::ApiError(409, "AUCTION_NOT_PENDING_RECEIPT",
                                "The auction is not awaiting receipt");
        if (auction.winningEscrowId.empty() || auction.winnerId.empty())
            throw std::runtime_error("winning escrow or winner is missing");
        if (context.member.id == auction.winnerId ||
            context.member.id == auction.creatorId ||
            (!auction.sellerId.empty() &&
             context.member.id == auction.sellerId))
            throw web::ApiError(
                403,
                "DISPUTE_CONFLICT",
                "A buyer, seller, or auction creator may not resolve this dispute");

        auto disputes = tx.execSqlSync(
            "SELECT id::text FROM dispute_cases "
            "WHERE organization_id = $1 AND escrow_id = $2 AND status = 'OPEN' "
            "FOR UPDATE",
            organizationId,
            auction.winningEscrowId);
        if (disputes.empty())
            throw web::ApiError(409, "DISPUTE_NOT_OPEN",
                                "No open dispute was found");
        const std::string disputeId = disputes[0]["id"].as<std::string>();

        const EscrowState escrow = loadEscrowForUpdate(
            tx, organizationId, auction.winningEscrowId);
        if (escrow.status != "HELD" ||
            escrow.buyerId != auction.winnerId)
            throw std::runtime_error("disputed escrow is not held");

        const std::string escrowWallet =
            systemWalletId(tx, organizationId, "ESCROW");

        if (resolution == "RESOLVED_BUYER")
        {
            const std::string buyerWallet =
                requireMemberWallet(tx,
                                    organizationId,
                                    auction.winnerId,
                                    "BUYER_WALLET_REQUIRED");
            refundEscrow(tx,
                         organizationId,
                         escrow,
                         buyerWallet,
                         escrowWallet,
                         context.member.id,
                         "auction",
                         auctionId,
                         "Dispute refund for auction " + auctionId);
            tx.execSqlSync(
                "UPDATE assets SET status = 'IN_INVENTORY', "
                "ownership_status = 'CLUB', owner_member_id = NULL "
                "WHERE id = $1 AND organization_id = $2",
                auction.assetId,
                organizationId);
            tx.execSqlSync(
                "UPDATE auctions SET status = 'FAILED' "
                "WHERE id = $1 AND organization_id = $2",
                auctionId,
                organizationId);
            tx.execSqlSync(
                "UPDATE auction_bids SET status = 'REFUNDED' "
                "WHERE auction_id = $1 AND organization_id = $2 "
                "AND status = 'WINNING'",
                auctionId,
                organizationId);
        }
        else
        {
            const std::string treasuryWallet =
                systemWalletId(tx, organizationId, "TREASURY");
            settleEscrow(tx,
                         organizationId,
                         auction.winningEscrowId,
                         escrow,
                         treasuryWallet,
                         escrowWallet,
                         context.member.id,
                         auctionId,
                         "Dispute settlement for auction " + auctionId);
            tx.execSqlSync(
                "UPDATE assets SET owner_member_id = $3, "
                "ownership_status = 'MEMBER', status = 'MEMBER_OWNED' "
                "WHERE id = $1 AND organization_id = $2",
                auction.assetId,
                organizationId,
                auction.winnerId);
            tx.execSqlSync(
                "UPDATE auctions SET status = 'COMPLETED' "
                "WHERE id = $1 AND organization_id = $2",
                auctionId,
                organizationId);
            tx.execSqlSync(
                "UPDATE auction_bids SET status = 'WINNING' "
                "WHERE auction_id = $1 AND organization_id = $2 "
                "AND status = 'WINNING'",
                auctionId,
                organizationId);
            tx.execSqlSync(
                "INSERT INTO inventory_movements "
                "(organization_id, asset_id, from_owner_member_id, "
                " to_owner_member_id, movement_type, notes) "
                "VALUES ($1, $2, $3, $4, 'AUCTION_SALE', $5)",
                organizationId,
                auction.assetId,
                treasuryMemberId(tx, organizationId),
                auction.winnerId,
                "Dispute resolved for seller; auction settled in DC");
        }

        tx.execSqlSync(
            "UPDATE dispute_cases SET status = $3, resolution = $4, "
            "resolved_by = $5, resolved_at = now() "
            "WHERE id = $1 AND organization_id = $2 AND status = 'OPEN'",
            disputeId,
            organizationId,
            resolution,
            notes,
            context.member.id);

        Json::Value payload;
        payload["auction_id"] = auctionId;
        payload["dispute_id"] = disputeId;
        payload["resolution"] = resolution;
        payload["notes"] = notes;
        payload["asset_id"] = auction.assetId;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "AUCTION_DISPUTE_RESOLVED",
                                         "auction",
                                         auctionId,
                                         payload);

        Json::Value response;
        response["auction_id"] = auctionId;
        response["status"] = resolution == "RESOLVED_BUYER" ? "FAILED"
                                                            : "COMPLETED";
        response["dispute"]["id"] = disputeId;
        response["dispute"]["status"] = resolution;
        return response;
    });
}

}  // namespace dcms::application
