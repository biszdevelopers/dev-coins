#include <gtest/gtest.h>

#include "domain/market/MatchingEngine.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using dcms::domain::MatchFill;
using dcms::domain::RestingOrder;

const MatchFill* findByOrderId(const std::vector<MatchFill>& fills,
                               const std::string& orderId)
{
    for (const auto& fill : fills)
    {
        if (fill.restingOrderId == orderId)
            return &fill;
    }
    return nullptr;
}

}  // namespace

TEST(MatchingEngineTest, BuysCrossingAsksAtRestingPrices)
{
    const std::vector<RestingOrder> asks{
        {"ask-1", "seller-1", 100, 5},
        {"ask-2", "seller-2", 101, 7},
        {"ask-3", "seller-3", 102, 4},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(true, 101, 10, "buyer", asks);

    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].restingOrderId, "ask-1");
    EXPECT_EQ(fills[0].price, 100);
    EXPECT_EQ(fills[0].quantity, 5);
    EXPECT_EQ(fills[1].restingOrderId, "ask-2");
    EXPECT_EQ(fills[1].price, 101);
    EXPECT_EQ(fills[1].quantity, 5);
}

TEST(MatchingEngineTest, PartiallyFillsOneRestingOrder)
{
    const std::vector<RestingOrder> asks{
        {"ask-1", "seller-1", 100, 10},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(true, 100, 4, "buyer", asks);

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].restingOrderId, "ask-1");
    EXPECT_EQ(fills[0].price, 100);
    EXPECT_EQ(fills[0].quantity, 4);
}

TEST(MatchingEngineTest, ConsumesAllCrossingLiquidityWhenQuantityExceedsBook)
{
    const std::vector<RestingOrder> asks{
        {"ask-1", "seller-1", 100, 5},
        {"ask-2", "seller-2", 101, 7},
        {"ask-3", "seller-3", 102, 4},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(true, 200, 100, "buyer", asks);

    ASSERT_EQ(fills.size(), 3u);
    EXPECT_EQ(fills[0].quantity, 5);
    EXPECT_EQ(fills[1].quantity, 7);
    EXPECT_EQ(fills[2].quantity, 4);
}

TEST(MatchingEngineTest, SellsToBidsAtRestingPrices)
{
    const std::vector<RestingOrder> bids{
        {"bid-1", "buyer-1", 105, 4},
        {"bid-2", "buyer-2", 103, 3},
        {"bid-3", "buyer-3", 99, 10},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(false, 100, 8, "seller", bids);

    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].restingOrderId, "bid-1");
    EXPECT_EQ(fills[0].price, 105);
    EXPECT_EQ(fills[0].quantity, 4);
    EXPECT_EQ(fills[1].restingOrderId, "bid-2");
    EXPECT_EQ(fills[1].price, 103);
    EXPECT_EQ(fills[1].quantity, 3);
}

TEST(MatchingEngineTest, SellLimitPriceIsInclusive)
{
    const std::vector<RestingOrder> bids{
        {"bid-1", "buyer-1", 105, 2},
        {"bid-2", "buyer-2", 103, 2},
        {"bid-3", "buyer-3", 100, 10},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(false, 103, 4, "seller", bids);

    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].quantity, 2);
    EXPECT_EQ(fills[1].restingOrderId, "bid-2");
    EXPECT_EQ(fills[1].price, 103);
    EXPECT_EQ(fills[1].quantity, 2);
}

TEST(MatchingEngineTest, BuyDoesNotCrossAboveLimit)
{
    const std::vector<RestingOrder> asks{
        {"ask-1", "seller-1", 100, 5},
    };

    EXPECT_TRUE(dcms::domain::matchIncomingOrder(true, 99, 10, "buyer", asks).empty());
}

TEST(MatchingEngineTest, SellDoesNotCrossBelowLimit)
{
    const std::vector<RestingOrder> bids{
        {"bid-1", "buyer-1", 99, 5},
    };

    EXPECT_TRUE(dcms::domain::matchIncomingOrder(false, 100, 10, "seller", bids).empty());
}

TEST(MatchingEngineTest, SkipsOwnRestingOrderAndContinuesDownTheBook)
{
    const std::vector<RestingOrder> asks{
        {"own-1", "incoming-member", 100, 5},
        {"other-1", "seller-1", 101, 5},
        {"own-2", "incoming-member", 102, 5},
        {"other-2", "seller-2", 103, 5},
    };

    const std::vector<MatchFill> fills = dcms::domain::matchIncomingOrder(
        true, 103, 10, "incoming-member", asks);

    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].restingOrderId, "other-1");
    EXPECT_EQ(fills[0].quantity, 5);
    EXPECT_EQ(fills[1].restingOrderId, "other-2");
    EXPECT_EQ(fills[1].quantity, 5);
    EXPECT_EQ(findByOrderId(fills, "own-1"), nullptr);
    EXPECT_EQ(findByOrderId(fills, "own-2"), nullptr);
}

TEST(MatchingEngineTest, SkipsAllOrdersWhenBookContainsOnlyOwnOrders)
{
    const std::vector<RestingOrder> asks{
        {"own-1", "incoming-member", 100, 5},
        {"own-2", "incoming-member", 101, 5},
    };

    EXPECT_TRUE(dcms::domain::matchIncomingOrder(
                    true, 101, 10, "incoming-member", asks)
                    .empty());
}

TEST(MatchingEngineTest, PreservesInputOrderForEqualPrices)
{
    const std::vector<RestingOrder> asks{
        {"first", "seller-1", 100, 5},
        {"second", "seller-2", 100, 5},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(true, 100, 7, "buyer", asks);

    ASSERT_EQ(fills.size(), 2u);
    EXPECT_EQ(fills[0].restingOrderId, "first");
    EXPECT_EQ(fills[0].quantity, 5);
    EXPECT_EQ(fills[1].restingOrderId, "second");
    EXPECT_EQ(fills[1].quantity, 2);
}

TEST(MatchingEngineTest, IgnoresRestingOrdersWithNonPositivePriceOrRemaining)
{
    const std::vector<RestingOrder> asks{
        {"zero-price", "seller-1", 0, 5},
        {"zero-remaining", "seller-2", 100, 0},
        {"negative-remaining", "seller-3", 101, -1},
        {"valid", "seller-4", 102, 2},
    };

    const std::vector<MatchFill> fills =
        dcms::domain::matchIncomingOrder(true, 200, 10, "buyer", asks);

    ASSERT_EQ(fills.size(), 1u);
    EXPECT_EQ(fills[0].restingOrderId, "valid");
    EXPECT_EQ(fills[0].quantity, 2);
}

TEST(MatchingEngineTest, ReturnsNoFillsForEmptyBook)
{
    EXPECT_TRUE(dcms::domain::matchIncomingOrder(true, 100, 10, "buyer", {}).empty());
}

TEST(MatchingEngineTest, ThrowsForZeroLimitPrice)
{
    EXPECT_THROW(dcms::domain::matchIncomingOrder(true, 0, 10, "buyer", {}),
                 std::invalid_argument);
}

TEST(MatchingEngineTest, ThrowsForNegativeLimitPrice)
{
    EXPECT_THROW(dcms::domain::matchIncomingOrder(false, -1, 10, "seller", {}),
                 std::invalid_argument);
}

TEST(MatchingEngineTest, ThrowsForZeroQuantity)
{
    EXPECT_THROW(dcms::domain::matchIncomingOrder(true, 100, 0, "buyer", {}),
                 std::invalid_argument);
}

TEST(MatchingEngineTest, ThrowsForNegativeQuantity)
{
    EXPECT_THROW(dcms::domain::matchIncomingOrder(true, 100, -1, "buyer", {}),
                 std::invalid_argument);
}
