#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application
{

class CardMarketService
{
  public:
    static Json::Value listings(const AuthContext& context, const std::string& rarity,
                                const std::string& collectionCode, int limit, int offset);

    static Json::Value myListings(const AuthContext& context);

    static Json::Value listCard(const AuthContext& context, const std::string& idempotencyKey,
                                const std::string& instanceId, std::int64_t priceXp);

    static Json::Value cancelListing(const AuthContext& context, const std::string& listingId);

    static Json::Value buyListing(const AuthContext& context, const std::string& idempotencyKey,
                                  const std::string& listingId);

    static Json::Value makeOffer(const AuthContext& context, const std::string& idempotencyKey,
                                 const std::string& instanceId, std::int64_t priceXp);

    static Json::Value offers(const AuthContext& context);

    static Json::Value respondOffer(const AuthContext& context, const std::string& idempotencyKey,
                                    const std::string& offerId, const std::string& action,
                                    std::int64_t counterPriceXp);

    static Json::Value proposeSwap(const AuthContext& context, const std::string& idempotencyKey,
                                   const std::string& offeredInstanceId,
                                   const std::string& requestedInstanceId);

    static Json::Value swaps(const AuthContext& context);

    static Json::Value respondSwap(const AuthContext& context, const std::string& idempotencyKey,
                                   const std::string& swapId, const std::string& action);

    static Json::Value sales(const AuthContext& context, int limit, int offset);
};

} // namespace dcms::application
