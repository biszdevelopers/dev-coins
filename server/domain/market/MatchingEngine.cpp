#include "domain/market/MatchingEngine.h"

#include <stdexcept>

namespace dcms::domain {

std::vector<MatchFill> matchIncomingOrder(bool incomingIsBuy,
                                          std::int64_t limitPrice,
                                          std::int64_t quantity,
                                          const std::string& incomingMemberId,
                                          const std::vector<RestingOrder>& resting)
{
    if (limitPrice <= 0 || quantity <= 0)
        throw std::invalid_argument("price and quantity must be positive");

    std::vector<MatchFill> fills;
    std::int64_t left = quantity;
    for (const auto& order : resting)
    {
        if (left == 0)
            break;
        if (order.remaining <= 0 || order.price <= 0)
            continue;
        if (incomingIsBuy ? order.price > limitPrice
                          : order.price < limitPrice)
            break;
        // Self-trade prevention: skip own resting orders without consuming
        // them, continuing down the book.
        if (!incomingMemberId.empty() && order.memberId == incomingMemberId)
            continue;
        const std::int64_t fillQuantity =
            order.remaining < left ? order.remaining : left;
        fills.push_back({order.id, order.price, fillQuantity});
        left -= fillQuantity;
    }
    return fills;
}

}  // namespace dcms::domain
