#include <gtest/gtest.h>

#include "domain/ai/AiSubsidy.h"

#include <cmath>

namespace {

dcms::domain::AiUsage usage()
{
    dcms::domain::AiUsage value;
    value.inputTokens = 1000000;
    value.outputTokens = 500000;
    value.cachedInputTokens = 0;
    value.reasoningUnits = 0;
    value.toolUnits = 0;
    value.toolCostMicro = 0;
    return value;
}

dcms::domain::AiPrice price()
{
    dcms::domain::AiPrice value;
    value.inputMicroPerMtok = 3000000;
    value.outputMicroPerMtok = 15000000;
    value.cachedInputMicroPerMtok = 0;
    value.reasoningMicroPerUnit = 0;
    value.toolMicroPerUnit = 0;
    value.discountBps = 0;
    value.creditMicro = 0;
    return value;
}

}  // namespace

TEST(AiSubsidyTest, ComputesTokenCostsInMicroDollars)
{
    EXPECT_EQ(dcms::domain::actualAiCostMicro(usage(), price()), 10500000);
}

TEST(AiSubsidyTest, AppliesDiscountsAndCredits)
{
    auto value = price();
    value.discountBps = 1000;
    value.creditMicro = 500000;
    EXPECT_EQ(dcms::domain::actualAiCostMicro(usage(), value), 8950000);
}

TEST(AiSubsidyTest, ComparatorCostIgnoresToolsAndCredits)
{
    auto value = price();
    value.creditMicro = 1000000;
    EXPECT_EQ(dcms::domain::comparatorAiCostMicro(usage(), value), 10500000);
}

TEST(AiSubsidyTest, QualityScoreMatchesTheFormula)
{
    EXPECT_DOUBLE_EQ(dcms::domain::normalizedCoreQuality(35, 25, 25), 100.0);
    EXPECT_DOUBLE_EQ(dcms::domain::normalizedCoreQuality(18, 13, 13),
                     51.76470588235294);
}

TEST(AiSubsidyTest, CeilingIsZeroBelowSeventyAndLinearAbove)
{
    EXPECT_DOUBLE_EQ(dcms::domain::qualitySubsidyCeiling(69.9), 0.0);
    EXPECT_NEAR(dcms::domain::qualitySubsidyCeiling(70.0), 0.03, 1e-12);
    EXPECT_NEAR(dcms::domain::qualitySubsidyCeiling(95.0), 0.1716666667,
                1e-9);
    EXPECT_NEAR(dcms::domain::qualitySubsidyCeiling(100.0), 0.20, 1e-12);
}

TEST(AiSubsidyTest, SubsidyUsesTheLowerOfQualityAndCostCaps)
{
    // Base 100 DC, quality 95, recognized $0.50, reference $0.005 per DC.
    const auto subsidy = dcms::domain::aiSubsidyMinorUnits(
        10000, dcms::domain::qualitySubsidyCeiling(95.0), 500000, 5000);
    EXPECT_EQ(subsidy, 1716);
}

TEST(AiSubsidyTest, SubsidyIsZeroWithoutQualityEligibility)
{
    EXPECT_EQ(dcms::domain::aiSubsidyMinorUnits(
                  10000, dcms::domain::qualitySubsidyCeiling(69.0), 500000, 5000),
              0);
}

TEST(AiSubsidyTest, XpIsThreePerWholeDc)
{
    EXPECT_EQ(dcms::domain::aiSubsidyXp(2500), 75);
    EXPECT_EQ(dcms::domain::aiSubsidyXp(0), 0);
}

TEST(AiSubsidyTest, RejectsInvalidInputs)
{
    EXPECT_THROW(dcms::domain::normalizedCoreQuality(-1, 0, 0),
                 std::invalid_argument);
    EXPECT_THROW(dcms::domain::qualitySubsidyCeiling(101.0),
                 std::invalid_argument);
    EXPECT_THROW(
        dcms::domain::aiSubsidyMinorUnits(100, 0.1, 100, 0),
        std::invalid_argument);
    EXPECT_THROW(dcms::domain::aiSubsidyXp(-1), std::invalid_argument);
}
