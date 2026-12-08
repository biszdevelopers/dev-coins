#include "domain/archive/ArchiveEconomy.h"

#include <stdexcept>

namespace dcms::domain
{

std::int64_t directPurchasePriceXp(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Common:
        return 100;
    case Rarity::Uncommon:
        return 180;
    case Rarity::Rare:
        return 350;
    case Rarity::Epic:
        return 750;
    case Rarity::Legendary:
        return 1500;
    }
    return 100;
}

int fragmentYield(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Common:
        return 1;
    case Rarity::Uncommon:
        return 2;
    case Rarity::Rare:
        return 5;
    case Rarity::Epic:
        return 15;
    case Rarity::Legendary:
        return 40;
    }
    return 1;
}

int craftingFragments(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Common:
        return 3;
    case Rarity::Uncommon:
        return 6;
    case Rarity::Rare:
        return 15;
    case Rarity::Epic:
        return 40;
    case Rarity::Legendary:
        return 100;
    }
    return 3;
}

std::int64_t craftingXp(Rarity rarity)
{
    switch (rarity)
    {
    case Rarity::Common:
        return 30;
    case Rarity::Uncommon:
        return 60;
    case Rarity::Rare:
        return 120;
    case Rarity::Epic:
        return 250;
    case Rarity::Legendary:
        return 500;
    }
    return 30;
}

std::int64_t marketplaceFee(std::int64_t priceXp)
{
    if (priceXp <= 0)
        throw std::invalid_argument("marketplace price must be positive");
    return (priceXp * kMarketplaceFeeBps + 9999) / 10000;
}

std::int64_t marketplaceProceeds(std::int64_t priceXp)
{
    return priceXp - marketplaceFee(priceXp);
}

bool isCustomizationTreatment(const std::string& treatment)
{
    return treatment == "INSCRIPTION" || treatment == "FRAME" || treatment == "REFINED" ||
           treatment == "FOIL" || treatment == "ENGRAVED" || treatment == "MASTERWORK" ||
           treatment == "ILLUMINATED";
}

std::int64_t customizationCostXp(const std::string& treatment)
{
    if (treatment == "INSCRIPTION")
        return 30;
    if (treatment == "FRAME")
        return 60;
    if (treatment == "REFINED")
        return 100;
    if (treatment == "FOIL")
        return 150;
    if (treatment == "ENGRAVED")
        return 250;
    if (treatment == "MASTERWORK")
        return 500;
    if (treatment == "ILLUMINATED")
        return 1000;
    throw std::invalid_argument("unknown customization treatment: " + treatment);
}

ScratchOutcome scratchOutcome(int rollBps)
{
    if (rollBps < 0 || rollBps >= 10000)
        throw std::invalid_argument("scratch roll must be in [0, 10000)");
    ScratchOutcome outcome;
    if (rollBps < 3500)
    {
        outcome.type = "XP";
        outcome.xp = 50;
    }
    else if (rollBps < 6000)
    {
        outcome.type = "XP";
        outcome.xp = 100;
    }
    else if (rollBps < 8000)
    {
        outcome.type = "FRAGMENTS";
        outcome.fragments = 2;
    }
    else if (rollBps < 9000)
    {
        outcome.type = "FRAGMENTS";
        outcome.fragments = 5;
    }
    else if (rollBps < 9600)
    {
        outcome.type = "TREATMENT";
        outcome.treatment = "FOIL";
    }
    else if (rollBps < 9900)
    {
        outcome.type = "DECORATION";
    }
    else
    {
        outcome.type = "COMMEMORATIVE";
    }
    return outcome;
}

CollectionMilestone collectionMilestone(int percent)
{
    if (percent >= 100)
        return {100, 300, false, true};
    if (percent >= 75)
        return {75, 150, true, false};
    if (percent >= 50)
        return {50, 100, false, false};
    if (percent >= 25)
        return {25, 50, false, false};
    return {};
}

} // namespace dcms::domain
