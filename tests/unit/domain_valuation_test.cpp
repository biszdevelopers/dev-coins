#include <gtest/gtest.h>

#include "domain/asset/Valuation.h"

#include <cstdint>
#include <stdexcept>

TEST(ValuationTest, AppliesHaircutAndConvertsToMinorUnits)
{
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(12000, 1000, 100),
              10800);
}

TEST(ValuationTest, NoHaircutUsesFullValue)
{
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(10000, 0, 100), 10000);
}

TEST(ValuationTest, ReferencePriceScalesOffer)
{
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(10000, 0, 200), 5000);
}

TEST(ValuationTest, RoundsDownToWholeMinorUnits)
{
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(1, 0, 6), 16);
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(10, 0, 3), 333);
}

TEST(ValuationTest, AcceptsMaximumSupportedUsdValue)
{
    EXPECT_EQ(dcms::domain::calculateAcquisitionOffer(100000000000LL, 0, 1),
              10000000000000LL);
}

TEST(ValuationTest, RejectsUsdValueAboveSupportedMaximum)
{
    EXPECT_THROW(
        dcms::domain::calculateAcquisitionOffer(100000000001LL, 0, 1),
        std::invalid_argument);
}

TEST(ValuationTest, RejectsZeroUsdValue)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(0, 0, 100),
                 std::invalid_argument);
}

TEST(ValuationTest, RejectsNegativeUsdValue)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(-1, 0, 100),
                 std::invalid_argument);
}

TEST(ValuationTest, RejectsNegativeHaircut)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(100, -1, 100),
                 std::invalid_argument);
}

TEST(ValuationTest, RejectsHaircutAbove10000BasisPoints)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(100, 10001, 100),
                 std::invalid_argument);
}

TEST(ValuationTest, RejectsZeroReferencePrice)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(100, 0, 0),
                 std::invalid_argument);
}

TEST(ValuationTest, RejectsNegativeReferencePrice)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(100, 0, -1),
                 std::invalid_argument);
}

TEST(ValuationTest, FullHaircutProducesZeroAndThrows)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(100, 10000, 100),
                 std::invalid_argument);
}

TEST(ValuationTest, OfferThatRoundsToZeroThrows)
{
    EXPECT_THROW(dcms::domain::calculateAcquisitionOffer(1, 9999, 1),
                 std::invalid_argument);
}
