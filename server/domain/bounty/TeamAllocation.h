#pragma once

#include <cstdint>
#include <vector>

namespace dcms::domain
{

constexpr int kTotalShareBps = 10000;

// Splits 10000 basis points as evenly as possible across the given number of
// recipients. Callers pass recipients in join order so that the remainder goes
// to the earliest joiners.
std::vector<int> equalSharesBps(int memberCount);

// Floor share of a minor-unit amount for the given basis points.
std::int64_t shareAmountMinor(std::int64_t totalMinor, int shareBps);

}  // namespace dcms::domain
