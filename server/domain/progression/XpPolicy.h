#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace dcms::domain
{

// XP rates are stored as thousandths of an XP per whole DC. The launch rate of
// 8 XP per DC is therefore 8000.
constexpr int kInitialXpRateMilli = 8000;
constexpr int kMinimumXpRateMilli = 4000;
constexpr int kMaximumXpRateMilli = 16000;

// Whole DC is represented in minor units (100 = 1 DC). Returns nullopt when the
// result would not fit in a signed 64-bit integer.
std::optional<std::int64_t> convertDcToXp(std::int64_t dcMinorUnits, int rateMilli);

// Automatic earned XP for an eligible contribution award: three per DC.
std::optional<std::int64_t> contributionXp(std::int64_t dcMinorUnits);

// Managed floating-rate update from the governing formula. Returns the current
// rate unchanged when fewer than seven days of reliable records exist.
int nextXpRateMilli(int currentRateMilli, double referenceUsdPerDc, double consumedXp28,
                    double issuedXp28, bool reliableData);

// Cumulative verified-experience threshold for a level (level 1 costs 0).
std::int64_t verifiedXpThreshold(int level);

// Highest verified level attained at the given cumulative experience.
int verifiedLevel(std::int64_t verifiedXp);

// Verified experience granted for an accepted bounty of the given reward class.
int verifiedExperienceForClass(const std::string& rewardClass);

} // namespace dcms::domain
