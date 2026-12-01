#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace dcms::domain {

struct WeightedObservation
{
    double ratio{0.0};
    double weight{1.0};
};

// Lower weighted median: the smallest observation whose cumulative weight
// reaches half of the total. Input is copied and sorted.
double weightedMedian(std::vector<WeightedObservation> observations);

struct FisherIndexInput
{
    std::vector<double> basePrices;
    std::vector<double> currentPrices;
    std::vector<double> baseQuantities;
    std::vector<double> currentQuantities;
};

// Fisher Ideal index = sqrt(Laspeyres * Paasche).
double fisherIdealIndex(const FisherIndexInput& input);

}  // namespace dcms::domain
