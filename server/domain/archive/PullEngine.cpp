#include "domain/archive/PullEngine.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace dcms::domain
{
namespace
{

std::uint64_t uniformBelow(std::uint64_t bound, const PullEngine::Random& random)
{
    if (bound == 0)
        throw std::invalid_argument("uniform bound must be positive");
    // Rejection sampling keeps discrete probabilities exact rather than
    // biasing low values through a plain modulo.
    const std::uint64_t limit = std::numeric_limits<std::uint64_t>::max() -
                                (std::numeric_limits<std::uint64_t>::max() % bound);
    for (int attempt = 0; attempt < 64; ++attempt)
    {
        const std::uint64_t value = random();
        if (value < limit)
            return value % bound;
    }
    throw std::runtime_error("random source produced no usable value");
}

Rarity weightedRarity(const int* weights, const std::vector<Rarity>& rarities,
                      const PullEngine::Random& random)
{
    int total = 0;
    for (const Rarity rarity : rarities)
        total += weights[static_cast<int>(rarity)];
    if (total <= 0)
        throw std::logic_error("rarity weights must be positive");
    int roll = static_cast<int>(uniformBelow(static_cast<std::uint64_t>(total), random));
    for (const Rarity rarity : rarities)
    {
        roll -= weights[static_cast<int>(rarity)];
        if (roll < 0)
            return rarity;
    }
    return rarities.back();
}

} // namespace

const char* rarityCode(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Common:
        return "COMMON";
    case Rarity::Uncommon:
        return "UNCOMMON";
    case Rarity::Rare:
        return "RARE";
    case Rarity::Epic:
        return "EPIC";
    case Rarity::Legendary:
        return "LEGENDARY";
    }
    return "COMMON";
}

Rarity parseRarity(const std::string& code)
{
    if (code == "COMMON")
        return Rarity::Common;
    if (code == "UNCOMMON")
        return Rarity::Uncommon;
    if (code == "RARE")
        return Rarity::Rare;
    if (code == "EPIC")
        return Rarity::Epic;
    if (code == "LEGENDARY")
        return Rarity::Legendary;
    throw std::invalid_argument("unknown rarity: " + code);
}

int rarityRank(Rarity rarity)
{
    return static_cast<int>(rarity);
}

int PullEngine::pityThreshold(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Rare:
        return 8;
    case Rarity::Epic:
        return 25;
    case Rarity::Legendary:
        return 60;
    default:
        return 0;
    }
}

void PullEngine::validatePool(const CardPool& pool)
{
    if (pool.cards.empty())
        throw std::invalid_argument("the card pool is empty");
    std::array<bool, kRarityCount> present{{false, false, false, false, false}};
    std::vector<std::string> ids;
    ids.reserve(pool.cards.size());
    for (const auto& card : pool.cards)
    {
        if (card.id.empty())
            throw std::invalid_argument("every pool card needs an id");
        present[static_cast<int>(card.rarity)] = true;
        ids.push_back(card.id);
    }
    for (int rarity = 0; rarity < kRarityCount; ++rarity)
    {
        if (!present[rarity])
            throw std::invalid_argument("the card pool must contain every "
                                        "advertised rarity");
    }
    std::sort(ids.begin(), ids.end());
    if (std::adjacent_find(ids.begin(), ids.end()) != ids.end())
        throw std::invalid_argument("duplicate card in the pool");
}

PullOutcome PullEngine::draw(const CardPool& pool, PullState& state, const Random& random)
{
    if (!random)
        throw std::invalid_argument("a random source is required");
    validatePool(pool);

    Rarity rarity = Rarity::Common;
    std::string guarantee;
    if (state.legendaryMisses >= pityThreshold(Rarity::Legendary) - 1)
    {
        rarity = Rarity::Legendary;
        guarantee = "LEGENDARY_PITY";
    }
    else if (state.epicMisses >= pityThreshold(Rarity::Epic) - 1)
    {
        rarity = weightedRarity(kRarityWeightBps, {Rarity::Epic, Rarity::Legendary}, random);
        guarantee = "EPIC_PITY";
    }
    else if (state.rareMisses >= pityThreshold(Rarity::Rare) - 1)
    {
        rarity = weightedRarity(kRarityWeightBps, {Rarity::Rare, Rarity::Epic, Rarity::Legendary},
                                random);
        guarantee = "RARE_PITY";
    }
    else
    {
        rarity = weightedRarity(
            kRarityWeightBps,
            {Rarity::Common, Rarity::Uncommon, Rarity::Rare, Rarity::Epic, Rarity::Legendary},
            random);
    }

    std::vector<const PoolCard*> featured;
    std::vector<const PoolCard*> ordinary;
    for (const auto& card : pool.cards)
    {
        if (card.rarity != rarity)
            continue;
        if (card.featured)
            featured.push_back(&card);
        else
            ordinary.push_back(&card);
    }
    if (ordinary.empty() && featured.empty())
        throw std::logic_error("selected rarity has no eligible cards");

    const int index = static_cast<int>(rarity);
    bool selectedFeatured = false;
    const PoolCard* selected = nullptr;
    if (featured.empty())
    {
        // No featured card exists at this rarity; do not consume a pending
        // guarantee that can never be satisfied.
        selected = ordinary[uniformBelow(ordinary.size(), random)];
    }
    else if (ordinary.empty())
    {
        selected = featured[uniformBelow(featured.size(), random)];
        selectedFeatured = true;
        state.featuredPending[index] = false;
    }
    else if (state.featuredPending[index])
    {
        selected = featured[uniformBelow(featured.size(), random)];
        selectedFeatured = true;
        state.featuredPending[index] = false;
    }
    else if (uniformBelow(2, random) == 0)
    {
        selected = featured[uniformBelow(featured.size(), random)];
        selectedFeatured = true;
    }
    else
    {
        selected = ordinary[uniformBelow(ordinary.size(), random)];
        state.featuredPending[index] = true;
    }

    if (rarityRank(rarity) >= rarityRank(Rarity::Rare))
        state.rareMisses = 0;
    else
        ++state.rareMisses;
    if (rarityRank(rarity) >= rarityRank(Rarity::Epic))
        state.epicMisses = 0;
    else
        ++state.epicMisses;
    if (rarity == Rarity::Legendary)
        state.legendaryMisses = 0;
    else
        ++state.legendaryMisses;

    PullOutcome outcome;
    outcome.cardId = selected->id;
    outcome.rarity = rarity;
    outcome.featured = selectedFeatured;
    outcome.guarantee = guarantee.empty() && selectedFeatured ? "FEATURED" : guarantee;
    return outcome;
}

PityAnalysis analyzeLegendaryPity(double baseProbability, int hardPity)
{
    if (!(baseProbability > 0.0 && baseProbability <= 1.0))
        throw std::invalid_argument("base probability must be in (0, 1]");
    if (hardPity < 1)
        throw std::invalid_argument("hard pity must be positive");
    PityAnalysis analysis;
    analysis.legendaryProbabilityWithin = 1.0 - std::pow(1.0 - baseProbability, hardPity);
    analysis.expectedPullsToLegendary =
        (1.0 - std::pow(1.0 - baseProbability, hardPity)) / baseProbability;
    return analysis;
}

} // namespace dcms::domain
