#include <gtest/gtest.h>

#include "domain/index/PriceIndex.h"

#include <cmath>
#include <stdexcept>
#include <vector>

namespace {

using dcms::domain::FisherIndexInput;
using dcms::domain::WeightedObservation;

FisherIndexInput twoGoodInput()
{
    return {
        {1.0, 2.0},
        {2.0, 2.0},
        {10.0, 5.0},
        {8.0, 6.0},
    };
}

}  // namespace

TEST(WeightedMedianTest, SingleObservationReturnsItsRatio)
{
    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian({{2.5, 10.0}}), 2.5);
}

TEST(WeightedMedianTest, OddNumberOfEqualWeightsReturnsMiddleRatio)
{
    const std::vector<WeightedObservation> observations{
        {3.0, 1.0},
        {1.0, 1.0},
        {2.0, 1.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 2.0);
}

TEST(WeightedMedianTest, EvenNumberOfEqualWeightsReturnsLowerMedian)
{
    const std::vector<WeightedObservation> observations{
        {1.0, 1.0},
        {2.0, 1.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 1.0);
}

TEST(WeightedMedianTest, ExactHalfBoundaryReturnsLowerObservation)
{
    const std::vector<WeightedObservation> observations{
        {1.0, 1.0},
        {2.0, 1.0},
        {3.0, 1.0},
        {4.0, 1.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 2.0);
}

TEST(WeightedMedianTest, HeavyWeightPullsMedianUpward)
{
    const std::vector<WeightedObservation> observations{
        {1.0, 1.0},
        {2.0, 3.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 2.0);
}

TEST(WeightedMedianTest, SortsObservationsByRatio)
{
    const std::vector<WeightedObservation> observations{
        {3.0, 1.0},
        {1.0, 1.0},
        {2.0, 1.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 2.0);
}

TEST(WeightedMedianTest, SupportsCategoryBalancedWeights)
{
    const std::vector<WeightedObservation> observations{
        {125.0, 5000.0},
        {100.0, 3000.0},
        {150.0, 1000.0},
        {112.5, 1000.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::weightedMedian(observations), 125.0);
}

TEST(WeightedMedianTest, EmptyObservationsThrow)
{
    EXPECT_THROW(dcms::domain::weightedMedian({}), std::invalid_argument);
}

TEST(WeightedMedianTest, ZeroWeightThrows)
{
    EXPECT_THROW(dcms::domain::weightedMedian({{1.0, 0.0}}),
                 std::invalid_argument);
}

TEST(WeightedMedianTest, NegativeWeightThrows)
{
    EXPECT_THROW(dcms::domain::weightedMedian({{1.0, -1.0}}),
                 std::invalid_argument);
}

TEST(WeightedMedianTest, ZeroRatioThrows)
{
    EXPECT_THROW(dcms::domain::weightedMedian({{0.0, 1.0}}),
                 std::invalid_argument);
}

TEST(WeightedMedianTest, NegativeRatioThrows)
{
    EXPECT_THROW(dcms::domain::weightedMedian({{-1.0, 1.0}}),
                 std::invalid_argument);
}

TEST(FisherIndexTest, EqualPeriodsReturnOne)
{
    const FisherIndexInput input{
        {1.0, 2.0, 3.0},
        {1.0, 2.0, 3.0},
        {4.0, 5.0, 6.0},
        {4.0, 5.0, 6.0},
    };

    EXPECT_DOUBLE_EQ(dcms::domain::fisherIdealIndex(input), 1.0);
}

TEST(FisherIndexTest, KnownTwoGoodExampleMatchesFormula)
{
    const double laspeyres = (2.0 * 10.0 + 2.0 * 5.0) / (1.0 * 10.0 + 2.0 * 5.0);
    const double paasche = (2.0 * 8.0 + 2.0 * 6.0) / (1.0 * 8.0 + 2.0 * 6.0);
    const double expected = std::sqrt(laspeyres * paasche);

    EXPECT_NEAR(dcms::domain::fisherIdealIndex(twoGoodInput()), expected, 1e-12);
    EXPECT_NEAR(expected, 1.449137674618944, 1e-12);
}

TEST(FisherIndexTest, KnownDocumentedExampleMatchesFormula)
{
    const FisherIndexInput input{
        {1000.0, 2000.0},
        {1100.0, 2000.0},
        {10.0, 5.0},
        {9.0, 6.0},
    };

    const double laspeyres = (1100.0 * 10.0 + 2000.0 * 5.0) / (1000.0 * 10.0 + 2000.0 * 5.0);
    const double paasche = (1100.0 * 9.0 + 2000.0 * 6.0) / (1000.0 * 9.0 + 2000.0 * 6.0);
    const double expected = std::sqrt(laspeyres * paasche);

    EXPECT_NEAR(dcms::domain::fisherIdealIndex(input), expected, 1e-12);
    EXPECT_NEAR(dcms::domain::fisherIdealIndex(input), 1.046422, 1e-6);
}

TEST(FisherIndexTest, DoublingAllPricesReturnsTwo)
{
    const FisherIndexInput input{
        {1.0, 2.0},
        {2.0, 4.0},
        {10.0, 5.0},
        {10.0, 5.0},
    };

    EXPECT_NEAR(dcms::domain::fisherIdealIndex(input), 2.0, 1e-12);
}

TEST(FisherIndexTest, EmptySeriesThrows)
{
    EXPECT_THROW(dcms::domain::fisherIdealIndex({}), std::invalid_argument);
}

TEST(FisherIndexTest, MismatchedCurrentPricesThrow)
{
    FisherIndexInput input = twoGoodInput();
    input.currentPrices = {2.0};

    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);
}

TEST(FisherIndexTest, MismatchedBaseQuantitiesThrow)
{
    FisherIndexInput input = twoGoodInput();
    input.baseQuantities = {10.0};

    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);
}

TEST(FisherIndexTest, MismatchedCurrentQuantitiesThrow)
{
    FisherIndexInput input = twoGoodInput();
    input.currentQuantities = {8.0};

    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);
}

TEST(FisherIndexTest, NonPositivePricesThrow)
{
    FisherIndexInput input = twoGoodInput();
    input.basePrices[0] = 0.0;
    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);

    input = twoGoodInput();
    input.currentPrices[1] = -1.0;
    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);
}

TEST(FisherIndexTest, NonPositiveQuantitiesThrow)
{
    FisherIndexInput input = twoGoodInput();
    input.baseQuantities[0] = 0.0;
    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);

    input = twoGoodInput();
    input.currentQuantities[1] = -1.0;
    EXPECT_THROW(dcms::domain::fisherIdealIndex(input), std::invalid_argument);
}
