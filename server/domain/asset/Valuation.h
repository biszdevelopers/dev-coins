#pragma once

#include <cstdint>

#include "domain/common/Money.h"

namespace dcms::domain {

// DC offer = V_usd * (1 - haircut) / P_reference.
// usdCents is the assessed fair market value in USD cents.
// referenceUsdCentsPerDc is the indicative purchasing power of 1 DC, in USD
// cents. Rounds down to the nearest DC minor unit (a conservative offer).
MinorUnits calculateAcquisitionOffer(std::int64_t usdCents,
                                     int haircutBps,
                                     std::int64_t referenceUsdCentsPerDc);

}  // namespace dcms::domain
