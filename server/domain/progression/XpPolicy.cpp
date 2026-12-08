#include "domain/progression/XpPolicy.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dcms::domain
{
namespace
{

constexpr std::int64_t kMinorUnitsPerDc = 100;
constexpr std::int64_t kXpMilliUnits = 1000;

std::int64_t multiplyDivide(std::int64_t value, std::int64_t numerator, std::int64_t denominator)
{
    const __int128 product = static_cast<__int128>(value) * static_cast<__int128>(numerator);
    const __int128 result = product / denominator;
    if (result > static_cast<__int128>(9223372036854775807LL) ||
        result < static_cast<__int128>(-9223372036854775807LL - 1))
        throw std::overflow_error("xp calculation overflow");
    return static_cast<std::int64_t>(result);
}

} // namespace

std::optional<std::int64_t> convertDcToXp(std::int64_t dcMinorUnits, int rateMilli)
{
    if (dcMinorUnits < 0 || rateMilli < kMinimumXpRateMilli || rateMilli > kMaximumXpRateMilli)
        return std::nullopt;
    const __int128 result =
        static_cast<__int128>(dcMinorUnits) * rateMilli / (kMinorUnitsPerDc * kXpMilliUnits);
    if (result > static_cast<__int128>(9223372036854775807LL))
        return std::nullopt;
    return static_cast<std::int64_t>(result);
}

std::optional<std::int64_t> contributionXp(std::int64_t dcMinorUnits)
{
    if (dcMinorUnits < kMinorUnitsPerDc)
        return std::nullopt;
    // Awards settle in whole DC; fractional remainder is not carried forward.
    const std::int64_t wholeDc = dcMinorUnits / kMinorUnitsPerDc;
    if (wholeDc > 9223372036854775807LL / 3)
        return std::nullopt;
    return wholeDc * 3;
}

int nextXpRateMilli(int currentRateMilli, double referenceUsdPerDc, double consumedXp28,
                    double issuedXp28, bool reliableData)
{
    if (currentRateMilli < kMinimumXpRateMilli || currentRateMilli > kMaximumXpRateMilli)
        throw std::invalid_argument("xp rate outside the managed range");
    if (!reliableData)
        return currentRateMilli;
    if (!(referenceUsdPerDc > 0.0) || !std::isfinite(referenceUsdPerDc))
        return currentRateMilli;
    if (consumedXp28 < 0.0 || issuedXp28 < 0.0)
        return currentRateMilli;

    const double momentum =
        std::clamp(std::sqrt((consumedXp28 + 1000.0) / (issuedXp28 + 1000.0)), 0.75, 1.25);
    const double target = 8.0 * (referenceUsdPerDc / 0.005) * momentum;
    const double current = currentRateMilli / 1000.0;
    const double bounded =
        std::min(16.0, std::max(4.0, std::min(1.1 * current, std::max(0.9 * current, target))));
    const long long milli = std::llround(bounded * 1000.0);
    return static_cast<int>(std::clamp<long long>(milli, kMinimumXpRateMilli, kMaximumXpRateMilli));
}

std::int64_t verifiedXpThreshold(int level)
{
    if (level < 1)
        throw std::invalid_argument("level must be at least 1");
    const std::int64_t n = level;
    const __int128 value = 25 * (n - 1) * (n + 2);
    if (value > static_cast<__int128>(9223372036854775807LL))
        throw std::overflow_error("verified experience threshold overflow");
    return static_cast<std::int64_t>(value);
}

int verifiedLevel(std::int64_t verifiedXp)
{
    if (verifiedXp < 0)
        throw std::invalid_argument("verified experience may not be negative");
    // V(n) = 25(n-1)(n+2). Solve n^2 + n - (2 + V/25) <= 0 and correct any
    // floating-point rounding at the boundary.
    const double root =
        (-1.0 + std::sqrt(9.0 + 4.0 * static_cast<double>(verifiedXp) / 25.0)) / 2.0;
    int level = std::max(1, static_cast<int>(std::floor(root)));
    while (verifiedXpThreshold(level + 1) <= verifiedXp)
        ++level;
    while (level > 1 && verifiedXpThreshold(level) > verifiedXp)
        --level;
    return level;
}

int verifiedExperienceForClass(const std::string& rewardClass)
{
    if (rewardClass == "MICRO")
        return 15;
    if (rewardClass == "ROUTINE")
        return 40;
    if (rewardClass == "SUBSTANTIAL")
        return 100;
    if (rewardClass == "ADVANCED")
        return 200;
    if (rewardClass == "STRATEGIC")
        return 400;
    if (rewardClass == "EXCEPTIONAL")
        return 700;
    return 0;
}

} // namespace dcms::domain
