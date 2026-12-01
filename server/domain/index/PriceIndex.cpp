#include "domain/index/PriceIndex.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dcms::domain {

double weightedMedian(std::vector<WeightedObservation> observations)
{
    if (observations.empty())
        throw std::invalid_argument("weighted median needs observations");

    double totalWeight = 0.0;
    for (const auto& observation : observations)
    {
        if (observation.weight <= 0.0)
            throw std::invalid_argument("observation weight must be positive");
        if (observation.ratio <= 0.0)
            throw std::invalid_argument("observation ratio must be positive");
        totalWeight += observation.weight;
    }

    std::sort(observations.begin(),
              observations.end(),
              [](const auto& left, const auto& right) {
                  return left.ratio < right.ratio;
              });

    const double half = totalWeight / 2.0;
    double cumulative = 0.0;
    for (const auto& observation : observations)
    {
        cumulative += observation.weight;
        if (cumulative >= half)
            return observation.ratio;
    }
    return observations.back().ratio;
}

double fisherIdealIndex(const FisherIndexInput& input)
{
    const std::size_t size = input.basePrices.size();
    if (size == 0 ||
        input.currentPrices.size() != size ||
        input.baseQuantities.size() != size ||
        input.currentQuantities.size() != size)
        throw std::invalid_argument("Fisher index series must have equal length");

    double baseAtBase = 0.0;
    double currentAtBase = 0.0;
    double baseAtCurrent = 0.0;
    double currentAtCurrent = 0.0;
    for (std::size_t i = 0; i < size; ++i)
    {
        const double basePrice = input.basePrices[i];
        const double currentPrice = input.currentPrices[i];
        const double baseQuantity = input.baseQuantities[i];
        const double currentQuantity = input.currentQuantities[i];
        if (basePrice <= 0.0 || currentPrice <= 0.0 || baseQuantity <= 0.0 ||
            currentQuantity <= 0.0)
            throw std::invalid_argument("prices and quantities must be positive");

        baseAtBase += basePrice * baseQuantity;
        currentAtBase += currentPrice * baseQuantity;
        baseAtCurrent += basePrice * currentQuantity;
        currentAtCurrent += currentPrice * currentQuantity;
    }
    if (baseAtBase <= 0.0 || baseAtCurrent <= 0.0)
        throw std::invalid_argument("index base expenditure must be positive");

    const double laspeyres = currentAtBase / baseAtBase;
    const double paasche = currentAtCurrent / baseAtCurrent;
    return std::sqrt(laspeyres * paasche);
}

}  // namespace dcms::domain
