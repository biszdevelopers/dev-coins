#include <gtest/gtest.h>

#include "domain/progression/XpPolicy.h"

namespace
{

TEST(XpPolicyTest, ConvertsTwentyFiveDcAtTheInitialRate)
{
    const auto xp = dcms::domain::convertDcToXp(2500, 8000);
    ASSERT_TRUE(xp.has_value());
    EXPECT_EQ(*xp, 200);
}

TEST(XpPolicyTest, ConversionRoundsDownAtTheSettlementBoundary)
{
    // 33.33 DC at 8 XP per DC is 266.64 XP.
    const auto xp = dcms::domain::convertDcToXp(3333, 8000);
    ASSERT_TRUE(xp.has_value());
    EXPECT_EQ(*xp, 266);
}

TEST(XpPolicyTest, ConversionRejectsRatesOutsideTheManagedRange)
{
    EXPECT_FALSE(dcms::domain::convertDcToXp(100, 3999).has_value());
    EXPECT_FALSE(dcms::domain::convertDcToXp(100, 16001).has_value());
    EXPECT_FALSE(dcms::domain::convertDcToXp(-100, 8000).has_value());
}

TEST(XpPolicyTest, ContributionXpUsesWholeDcOnly)
{
    const auto xp = dcms::domain::contributionXp(15000);
    ASSERT_TRUE(xp.has_value());
    EXPECT_EQ(*xp, 450);

    const auto partial = dcms::domain::contributionXp(15099);
    ASSERT_TRUE(partial.has_value());
    EXPECT_EQ(*partial, 450);

    EXPECT_FALSE(dcms::domain::contributionXp(99).has_value());
    EXPECT_FALSE(dcms::domain::contributionXp(0).has_value());
}

TEST(XpPolicyTest, ContributionXpHandlesTheLargestSupportedAmount)
{
    const auto xp = dcms::domain::contributionXp(9223372036854775807LL);
    ASSERT_TRUE(xp.has_value());
    EXPECT_EQ(*xp, (9223372036854775807LL / 100) * 3);
}

TEST(XpPolicyTest, RateStaysPutWithoutReliableData)
{
    EXPECT_EQ(dcms::domain::nextXpRateMilli(8000, 0.005, 1000, 1000, false), 8000);
    EXPECT_EQ(dcms::domain::nextXpRateMilli(8000, 0.0, 1000, 1000, true), 8000);
}

TEST(XpPolicyTest, RateTargetsStablePriceAtInitialRate)
{
    EXPECT_EQ(dcms::domain::nextXpRateMilli(8000, 0.005, 1000, 1000, true), 8000);
}

TEST(XpPolicyTest, RateAdjustmentIsBoundedToTenPercentPerStep)
{
    EXPECT_EQ(dcms::domain::nextXpRateMilli(8000, 1.0, 5000, 0, true), 8800);
    EXPECT_EQ(dcms::domain::nextXpRateMilli(8000, 0.0001, 0, 5000, true), 7200);
}

TEST(XpPolicyTest, RateClampsToTheManagedRange)
{
    EXPECT_EQ(dcms::domain::nextXpRateMilli(15800, 1.0, 5000, 0, true), 16000);
    EXPECT_EQ(dcms::domain::nextXpRateMilli(4200, 0.0001, 0, 5000, true), 4000);
}

TEST(XpPolicyTest, VerifiedThresholdsMatchTheGoverningTable)
{
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(1), 0);
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(2), 100);
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(5), 700);
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(10), 2700);
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(15), 5950);
    EXPECT_EQ(dcms::domain::verifiedXpThreshold(20), 10450);
}

TEST(XpPolicyTest, VerifiedLevelRespectsBoundaries)
{
    EXPECT_EQ(dcms::domain::verifiedLevel(0), 1);
    EXPECT_EQ(dcms::domain::verifiedLevel(99), 1);
    EXPECT_EQ(dcms::domain::verifiedLevel(100), 2);
    EXPECT_EQ(dcms::domain::verifiedLevel(699), 4);
    EXPECT_EQ(dcms::domain::verifiedLevel(700), 5);
    EXPECT_EQ(dcms::domain::verifiedLevel(10449), 19);
    EXPECT_EQ(dcms::domain::verifiedLevel(10450), 20);
}

TEST(XpPolicyTest, VerifiedClassTotals)
{
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("MICRO"), 15);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("ROUTINE"), 40);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("SUBSTANTIAL"), 100);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("ADVANCED"), 200);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("STRATEGIC"), 400);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("EXCEPTIONAL"), 700);
    EXPECT_EQ(dcms::domain::verifiedExperienceForClass("UNKNOWN"), 0);
}

} // namespace
