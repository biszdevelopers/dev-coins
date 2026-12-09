#include "domain/bounty/TeamAllocation.h"

namespace dcms::domain
{

std::vector<int> equalSharesBps(int memberCount)
{
    std::vector<int> shares;
    if (memberCount <= 0)
        return shares;
    const int base = kTotalShareBps / memberCount;
    const int remainder = kTotalShareBps % memberCount;
    shares.reserve(static_cast<std::size_t>(memberCount));
    for (int index = 0; index < memberCount; ++index)
        shares.push_back(base + (index < remainder ? 1 : 0));
    return shares;
}

std::int64_t shareAmountMinor(std::int64_t totalMinor, int shareBps)
{
    if (totalMinor <= 0 || shareBps <= 0)
        return 0;
    // Avoid overflowing totalMinor * shareBps for the maximum reward size.
    return (totalMinor / kTotalShareBps) * shareBps +
           (totalMinor % kTotalShareBps) * shareBps / kTotalShareBps;
}

}  // namespace dcms::domain
