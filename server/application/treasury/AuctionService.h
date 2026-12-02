#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

struct AuctionCreateInput
{
    std::string assetId;
    std::int64_t reservePrice{0};
    std::int64_t minIncrement{1};
    std::string endsAt;
};

Json::Value listAuctions(const AuthContext& context,
                         const std::string& status,
                         int limit,
                         int offset);
Json::Value getAuction(const AuthContext& context,
                       const std::string& auctionId);
Json::Value createAuction(const AuthContext& context,
                          const AuctionCreateInput& input,
                          const std::string& idempotencyKey);
Json::Value placeBid(const AuthContext& context,
                     const std::string& auctionId,
                     std::int64_t amount,
                     const std::string& idempotencyKey);
Json::Value closeAuction(const AuthContext& context,
                         const std::string& auctionId);
// Close every OPEN auction whose ends_at has passed. Safe to call from a
// background thread and from multiple server instances.
void closeExpiredAuctions();
Json::Value confirmReceipt(const AuthContext& context,
                           const std::string& auctionId);
Json::Value openDispute(const AuthContext& context,
                        const std::string& auctionId,
                        const std::string& reason);
Json::Value resolveDispute(const AuthContext& context,
                           const std::string& auctionId,
                           const std::string& resolution,
                           const std::string& notes);

}  // namespace dcms::application
