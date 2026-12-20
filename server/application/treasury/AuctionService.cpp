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
#include <vector>

#include "application/ledger/LedgerService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/AuctionServiceRepository.h"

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
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectIndexSnapshots(transaction, organizationId);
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

Json::Value auctionJson(const dcms::infrastructure::Row& row)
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


AuctionState loadAuctionForUpdate(infrastructure::Transaction& transaction,
                                  const std::string& organizationId,
                                  const std::string& auctionId)
{
    requireAuctionId(auctionId);
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectAuctions(transaction, auctionId, organizationId);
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
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectAuctionBids(transaction, auctionId, organizationId);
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
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectEscrows(transaction, escrowId, organizationId);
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
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectWallets(transaction, organizationId, memberId);
    if (rows.empty())
        throw web::ApiError(422, errorCode, "Member wallet not found");
    return rows[0]["id"].as<std::string>();
}

std::string treasuryMemberId(infrastructure::Transaction& transaction,
                             const std::string& organizationId)
{
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectMembers(transaction, organizationId);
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
    infrastructure::repositories::AuctionServiceRepository::updateEscrows(transaction, escrowId, organizationId);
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
    infrastructure::repositories::AuctionServiceRepository::updateEscrows2(transaction, escrow.id, organizationId);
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

    auto totals = infrastructure::repositories::AuctionServiceRepository::selectAuctions2(client, organizationId, status);

    auto rows = infrastructure::repositories::AuctionServiceRepository::query10(client, organizationId, status, limit, offset);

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

    auto rows = infrastructure::repositories::AuctionServiceRepository::query11(client, auctionId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "NOT_FOUND", "Auction not found");

    auto assetRows = infrastructure::repositories::AuctionServiceRepository::selectAssets(client, rows[0]["asset_id"].as<std::string>(), organizationId);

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

    auto bidRows = infrastructure::repositories::AuctionServiceRepository::selectAuctionBids2(client, auctionId, organizationId);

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
            auto replay = infrastructure::repositories::AuctionServiceRepository::query14(tx, *existing, organizationId);
            if (replay.empty())
                throw web::ApiError(409,
                                    "IDEMPOTENCY_KEY_REUSED",
                                    "The idempotency key belongs to another auction");
            Json::Value response;
            response["auction"] = auctionJson(replay[0]);
            response["idempotent_replay"] = true;
            return response;
        }
        auto assets = infrastructure::repositories::AuctionServiceRepository::selectAssets2(tx, input.assetId, organizationId);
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

        auto treasuryRows = infrastructure::repositories::AuctionServiceRepository::selectMembers2(tx, organizationId);
        if (treasuryRows.empty())
            throw web::ApiError(409, "TREASURY_NOT_CONFIGURED",
                                "The treasury member is not configured");
        const std::string treasuryId =
            treasuryRows[0]["id"].as<std::string>();

        auto activeAuctions = infrastructure::repositories::AuctionServiceRepository::selectAuctions3(tx, organizationId, input.assetId);
        if (!activeAuctions.empty())
            throw web::ApiError(409,
                                "ASSET_ALREADY_AUCTIONED",
                                "The asset already has an active auction");

        const bool acceptableTiming = [&]() {
            try
            {
                auto timing = infrastructure::repositories::AuctionServiceRepository::selectQuery18(tx, input.endsAt);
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

        auto inserted = infrastructure::repositories::AuctionServiceRepository::insertAuctions(tx, organizationId, input.assetId, treasuryId, input.reservePrice, input.minIncrement, input.endsAt, context.member.id);
        const std::string auctionId = inserted[0]["id"].as<std::string>();
        completeIdempotentOperation(tx,
                                    organizationId,
                                    context.member.id,
                                    "auction.create",
                                    idempotencyKey,
                                    auctionId);

        infrastructure::repositories::AuctionServiceRepository::updateAssets(tx, input.assetId, organizationId);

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

        auto created = infrastructure::repositories::AuctionServiceRepository::query21(tx, auctionId, organizationId);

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
            auto replay = infrastructure::repositories::AuctionServiceRepository::selectAuctionBids3(tx, *existing, organizationId, auctionId);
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

        auto bidder = infrastructure::repositories::AuctionServiceRepository::selectMembers3(tx, context.member.id, organizationId);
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

        std::string previousWallet;
        if (previous)
            previousWallet =
                requireMemberWallet(tx,
                                    organizationId,
                                    previous->bidderId,
                                    "BIDDER_WALLET_REQUIRED");
        std::vector<std::string> walletIds = {escrowWallet, bidderWallet};
        if (!previousWallet.empty())
            walletIds.push_back(previousWallet);
        std::sort(walletIds.begin(), walletIds.end());
        walletIds.erase(std::unique(walletIds.begin(), walletIds.end()),
                        walletIds.end());
        for (const auto& walletId : walletIds)
            lockedWalletBalance(tx, organizationId, walletId);

        if (previous)
        {
            infrastructure::repositories::AuctionServiceRepository::updateAuctionBids(tx, previous->id);
            const EscrowState previousEscrow = loadEscrowForUpdate(
                tx, organizationId, previous->escrowId);
            if (previousEscrow.status != "HELD" ||
                previousEscrow.buyerId != previous->bidderId ||
                previousEscrow.amount != previous->amount)
                throw std::runtime_error("previous bid escrow is inconsistent");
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

        auto escrow = infrastructure::repositories::AuctionServiceRepository::insertEscrows(tx, organizationId, context.member.id, amount, auctionId);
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

        auto bid = infrastructure::repositories::AuctionServiceRepository::insertAuctionBids(tx, organizationId, auctionId, context.member.id, amount, escrowId);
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
            infrastructure::repositories::AuctionServiceRepository::updateAuctions(tx, auctionId, organizationId);
            infrastructure::repositories::AuctionServiceRepository::updateAssets2(tx, auction.assetId, organizationId);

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

        infrastructure::repositories::AuctionServiceRepository::updateAuctions2(tx, auctionId, organizationId, winner->bidderId, winner->amount, winner->escrowId);
        infrastructure::repositories::AuctionServiceRepository::updateAuctionBids2(tx, winner->id);
        infrastructure::repositories::AuctionServiceRepository::updateAssets3(tx, auction.assetId, organizationId);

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
    auto rows = infrastructure::repositories::AuctionServiceRepository::selectAuctions4(infrastructure::Database::client());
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

        auto openDisputes = infrastructure::repositories::AuctionServiceRepository::selectDisputeCases(tx, organizationId, auction.winningEscrowId);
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

        infrastructure::repositories::AuctionServiceRepository::updateAssets4(tx, auction.assetId, organizationId, context.member.id);
        infrastructure::repositories::AuctionServiceRepository::updateAuctions3(tx, auctionId, organizationId);
        infrastructure::repositories::AuctionServiceRepository::updateAuctionBids3(tx, auctionId, organizationId);

        infrastructure::repositories::AuctionServiceRepository::insertInventoryMovements(tx, organizationId, auction.assetId, treasuryMemberId(tx, organizationId), context.member.id, "Auction settled in DC; physical transfer confirmed by winner");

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

        auto existing = infrastructure::repositories::AuctionServiceRepository::selectDisputeCases2(tx, organizationId, auction.winningEscrowId);
        if (!existing.empty())
            throw web::ApiError(409, "DISPUTE_ALREADY_OPEN",
                                "An open dispute already exists");

        auto inserted = infrastructure::repositories::AuctionServiceRepository::insertDisputeCases(tx, organizationId, auction.winningEscrowId, context.member.id, reason);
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

        auto disputes = infrastructure::repositories::AuctionServiceRepository::selectDisputeCases3(tx, organizationId, auction.winningEscrowId);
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
            infrastructure::repositories::AuctionServiceRepository::updateAssets5(tx, auction.assetId, organizationId);
            infrastructure::repositories::AuctionServiceRepository::updateAuctions4(tx, auctionId, organizationId);
            infrastructure::repositories::AuctionServiceRepository::updateAuctionBids4(tx, auctionId, organizationId);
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
            infrastructure::repositories::AuctionServiceRepository::updateAssets6(tx, auction.assetId, organizationId, auction.winnerId);
            infrastructure::repositories::AuctionServiceRepository::updateAuctions5(tx, auctionId, organizationId);
            infrastructure::repositories::AuctionServiceRepository::updateAuctionBids5(tx, auctionId, organizationId);
            infrastructure::repositories::AuctionServiceRepository::insertInventoryMovements2(tx, organizationId, auction.assetId, treasuryMemberId(tx, organizationId), auction.winnerId, "Dispute resolved for seller; auction settled in DC");
        }

        infrastructure::repositories::AuctionServiceRepository::updateDisputeCases(tx, disputeId, organizationId, resolution, notes, context.member.id);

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
