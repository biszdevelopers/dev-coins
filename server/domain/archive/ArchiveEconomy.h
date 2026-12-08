#pragma once

#include <cstdint>
#include <string>

#include "domain/archive/PullEngine.h"

namespace dcms::domain
{

constexpr int kMarketplaceFeeBps = 500;
constexpr std::int64_t kPullsPerVoucher = 40;

std::int64_t directPurchasePriceXp(Rarity rarity);
int fragmentYield(Rarity rarity);
int craftingFragments(Rarity rarity);
std::int64_t craftingXp(Rarity rarity);

// ceil(5% of price), in whole XP.
std::int64_t marketplaceFee(std::int64_t priceXp);
std::int64_t marketplaceProceeds(std::int64_t priceXp);

std::int64_t customizationCostXp(const std::string& treatment);
bool isCustomizationTreatment(const std::string& treatment);

struct ScratchOutcome
{
    std::string type;
    std::int64_t xp{0};
    int fragments{0};
    std::string treatment;
};

// Maps a uniform roll in [0, 10000) to the published scratch-card table.
ScratchOutcome scratchOutcome(int rollBps);

struct CollectionMilestone
{
    int percent{0};
    std::int64_t xp{0};
    bool decoration{false};
    bool commemorativeEdition{false};
};

// Returns the milestone reached at the given distinct-ownership percentage,
// or a zero-percent milestone when no threshold has been reached.
CollectionMilestone collectionMilestone(int percent);

} // namespace dcms::domain
