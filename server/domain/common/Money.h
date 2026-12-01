#pragma once

#include <cstdint>
#include <string>

namespace dcms {

// All DC amounts are stored and transported as integer minor units.
// 1 DC = 100 minor units. Never use floating point for money.
using MinorUnits = std::int64_t;

constexpr int kMinorUnitsPerDc = 100;

std::string formatDc(MinorUnits amount);

// Accepts "12", "12.5" and "12.50". Rejects more than two decimals.
bool parseDc(const std::string& text, MinorUnits& out);

}  // namespace dcms
