#include "domain/asset/Valuation.h"

#include <stdexcept>

namespace dcms::domain {

MinorUnits calculateAcquisitionOffer(std::int64_t usdCents,
                                     int haircutBps,
                                     std::int64_t referenceUsdCentsPerDc)
{
    if (usdCents <= 0 || usdCents > 100000000000LL)
        throw std::invalid_argument("USD value is outside the supported range");
    if (haircutBps < 0 || haircutBps > 10000)
        throw std::invalid_argument("haircut must be between 0 and 10000 basis points");
    if (referenceUsdCentsPerDc <= 0 ||
        referenceUsdCentsPerDc > 1000000000LL)
        throw std::invalid_argument(
            "reference purchasing power is outside the supported range");

    // Numerator magnitude stays below 1e17 with the enforced USD ceiling, so
    // this cannot overflow int64.
    const std::int64_t numerator =
        usdCents * (10000 - haircutBps) * kMinorUnitsPerDc;
    const std::int64_t denominator = 10000LL * referenceUsdCentsPerDc;
    const std::int64_t offer = numerator / denominator;
    if (offer <= 0)
        throw std::invalid_argument("calculated DC offer is zero");
    return offer;
}

}  // namespace dcms::domain
