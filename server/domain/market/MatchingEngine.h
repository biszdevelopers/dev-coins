#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dcms::domain {

struct RestingOrder
{
    std::string id;
    std::string memberId;
    std::int64_t price{0};
    std::int64_t remaining{0};
};

struct MatchFill
{
    std::string restingOrderId;
    std::int64_t price{0};
    std::int64_t quantity{0};
};

// Price-time priority over a best-first resting book. Incoming orders never
// trade with themselves. The trade executes at the resting order's price.
std::vector<MatchFill> matchIncomingOrder(bool incomingIsBuy,
                                          std::int64_t limitPrice,
                                          std::int64_t quantity,
                                          const std::string& incomingMemberId,
                                          const std::vector<RestingOrder>& resting);

}  // namespace dcms::domain
