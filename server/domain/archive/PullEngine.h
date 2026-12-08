#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace dcms::domain
{

enum class Rarity
{
    Common = 0,
    Uncommon = 1,
    Rare = 2,
    Epic = 3,
    Legendary = 4
};

constexpr int kRarityCount = 5;
constexpr int kRarityWeightBps[kRarityCount] = {5500, 2700, 1300, 400, 100};

const char* rarityCode(Rarity rarity);
Rarity parseRarity(const std::string& code);
int rarityRank(Rarity rarity);

struct PoolCard
{
    std::string id;
    Rarity rarity{Rarity::Common};
    bool featured{false};
};

struct CardPool
{
    std::vector<PoolCard> cards;
};

// Consecutive pulls since the last qualifying result. A result at or above a
// rarity resets that rarity's counter.
struct PullState
{
    int rareMisses{0};
    int epicMisses{0};
    int legendaryMisses{0};
    std::array<bool, kRarityCount> featuredPending{{false, false, false, false, false}};
};

struct PullOutcome
{
    std::string cardId;
    Rarity rarity{Rarity::Common};
    bool featured{false};
    std::string guarantee;
};

// Server-authoritative pull selection. The random source must be a
// cryptographically secure generator in production; tests inject a
// deterministic generator.
class PullEngine
{
  public:
    using Random = std::function<std::uint64_t()>;

    static void validatePool(const CardPool& pool);
    static PullOutcome draw(const CardPool& pool, PullState& state, const Random& random);

    static int pityThreshold(Rarity rarity);
};

// Recomputes the rarity distribution implied by the hard-pity guarantees for a
// simplified independent model. This is analysis only and never issues cards.
struct PityAnalysis
{
    double legendaryProbabilityWithin{1.0};
    double expectedPullsToLegendary{60.0};
};

PityAnalysis analyzeLegendaryPity(double baseProbability, int hardPity);

} // namespace dcms::domain
