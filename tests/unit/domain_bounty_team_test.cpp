#include <gtest/gtest.h>

#include <numeric>

#include "domain/bounty/TeamAllocation.h"

namespace dcms::domain
{
namespace
{

TEST(TeamAllocation, EmptyTeamHasNoShares)
{
    EXPECT_TRUE(equalSharesBps(0).empty());
    EXPECT_TRUE(equalSharesBps(-3).empty());
}

TEST(TeamAllocation, SingleMemberReceivesEverything)
{
    const auto shares = equalSharesBps(1);
    ASSERT_EQ(shares.size(), 1u);
    EXPECT_EQ(shares[0], 10000);
}

TEST(TeamAllocation, SplitIsEvenAndOrdered)
{
    const auto shares = equalSharesBps(3);
    ASSERT_EQ(shares.size(), 3u);
    EXPECT_EQ(shares[0], 3334);
    EXPECT_EQ(shares[1], 3333);
    EXPECT_EQ(shares[2], 3333);
    EXPECT_EQ(std::accumulate(shares.begin(), shares.end(), 0), 10000);
}

TEST(TeamAllocation, NeverExceedsEightMemberTeams)
{
    for (int count = 1; count <= 8; ++count)
    {
        const auto shares = equalSharesBps(count);
        ASSERT_EQ(shares.size(), static_cast<std::size_t>(count));
        EXPECT_EQ(std::accumulate(shares.begin(), shares.end(), 0), 10000);
        for (int share : shares)
            EXPECT_GE(share, 10000 / count);
    }
}

TEST(TeamAllocation, ShareAmountFloors)
{
    EXPECT_EQ(shareAmountMinor(101, 5000), 50);
    EXPECT_EQ(shareAmountMinor(999, 3333), 332);
    EXPECT_EQ(shareAmountMinor(1000000000000000LL, 3333),
              333300000000000LL);
    EXPECT_EQ(shareAmountMinor(500, 0), 0);
    EXPECT_EQ(shareAmountMinor(0, 10000), 0);
}

}  // namespace
}  // namespace dcms::domain
