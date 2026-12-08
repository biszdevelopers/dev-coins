#include <gtest/gtest.h>

#include "domain/archive/ArchiveEconomy.h"

namespace
{

TEST(ArchiveEconomyTest, DirectPurchasePricesMatchTheCatalog)
{
    using dcms::domain::Rarity;
    EXPECT_EQ(dcms::domain::directPurchasePriceXp(Rarity::Common), 100);
    EXPECT_EQ(dcms::domain::directPurchasePriceXp(Rarity::Uncommon), 180);
    EXPECT_EQ(dcms::domain::directPurchasePriceXp(Rarity::Rare), 350);
    EXPECT_EQ(dcms::domain::directPurchasePriceXp(Rarity::Epic), 750);
    EXPECT_EQ(dcms::domain::directPurchasePriceXp(Rarity::Legendary), 1500);
}

TEST(ArchiveEconomyTest, FragmentTablesMatchTheGoverningSchedule)
{
    using dcms::domain::Rarity;
    EXPECT_EQ(dcms::domain::fragmentYield(Rarity::Common), 1);
    EXPECT_EQ(dcms::domain::fragmentYield(Rarity::Uncommon), 2);
    EXPECT_EQ(dcms::domain::fragmentYield(Rarity::Rare), 5);
    EXPECT_EQ(dcms::domain::fragmentYield(Rarity::Epic), 15);
    EXPECT_EQ(dcms::domain::fragmentYield(Rarity::Legendary), 40);
    EXPECT_EQ(dcms::domain::craftingFragments(Rarity::Common), 3);
    EXPECT_EQ(dcms::domain::craftingFragments(Rarity::Legendary), 100);
    EXPECT_EQ(dcms::domain::craftingXp(Rarity::Common), 30);
    EXPECT_EQ(dcms::domain::craftingXp(Rarity::Legendary), 500);
}

TEST(ArchiveEconomyTest, MarketplaceFeeRoundsUp)
{
    EXPECT_EQ(dcms::domain::marketplaceFee(40), 2);
    EXPECT_EQ(dcms::domain::marketplaceProceeds(40), 38);
    EXPECT_EQ(dcms::domain::marketplaceFee(100), 5);
    EXPECT_EQ(dcms::domain::marketplaceProceeds(100), 95);
    EXPECT_EQ(dcms::domain::marketplaceFee(250), 13);
    EXPECT_EQ(dcms::domain::marketplaceProceeds(250), 237);
    EXPECT_EQ(dcms::domain::marketplaceFee(500), 25);
    EXPECT_EQ(dcms::domain::marketplaceProceeds(500), 475);
    EXPECT_EQ(dcms::domain::marketplaceFee(1000), 50);
    EXPECT_EQ(dcms::domain::marketplaceProceeds(1000), 950);
    EXPECT_EQ(dcms::domain::marketplaceFee(1), 1);
}

TEST(ArchiveEconomyTest, CustomizationCostsMatchTheSchedule)
{
    EXPECT_EQ(dcms::domain::customizationCostXp("INSCRIPTION"), 30);
    EXPECT_EQ(dcms::domain::customizationCostXp("FRAME"), 60);
    EXPECT_EQ(dcms::domain::customizationCostXp("REFINED"), 100);
    EXPECT_EQ(dcms::domain::customizationCostXp("FOIL"), 150);
    EXPECT_EQ(dcms::domain::customizationCostXp("ENGRAVED"), 250);
    EXPECT_EQ(dcms::domain::customizationCostXp("MASTERWORK"), 500);
    EXPECT_EQ(dcms::domain::customizationCostXp("ILLUMINATED"), 1000);
    EXPECT_THROW(dcms::domain::customizationCostXp("STANDARD"), std::invalid_argument);
    EXPECT_TRUE(dcms::domain::isCustomizationTreatment("FOIL"));
    EXPECT_FALSE(dcms::domain::isCustomizationTreatment("STANDARD"));
}

TEST(ArchiveEconomyTest, ScratchOutcomesFollowThePublishedDistribution)
{
    EXPECT_EQ(dcms::domain::scratchOutcome(0).xp, 50);
    EXPECT_EQ(dcms::domain::scratchOutcome(3499).xp, 50);
    EXPECT_EQ(dcms::domain::scratchOutcome(3500).xp, 100);
    EXPECT_EQ(dcms::domain::scratchOutcome(5999).xp, 100);
    EXPECT_EQ(dcms::domain::scratchOutcome(6000).fragments, 2);
    EXPECT_EQ(dcms::domain::scratchOutcome(7999).fragments, 2);
    EXPECT_EQ(dcms::domain::scratchOutcome(8000).fragments, 5);
    EXPECT_EQ(dcms::domain::scratchOutcome(9000).treatment, "FOIL");
    EXPECT_EQ(dcms::domain::scratchOutcome(9600).type, "DECORATION");
    EXPECT_EQ(dcms::domain::scratchOutcome(9900).type, "COMMEMORATIVE");
    EXPECT_EQ(dcms::domain::scratchOutcome(9999).type, "COMMEMORATIVE");
    EXPECT_THROW(dcms::domain::scratchOutcome(10000), std::invalid_argument);
    EXPECT_THROW(dcms::domain::scratchOutcome(-1), std::invalid_argument);
}

TEST(ArchiveEconomyTest, CollectionMilestonesMatchTheSchedule)
{
    EXPECT_EQ(dcms::domain::collectionMilestone(24).percent, 0);
    EXPECT_EQ(dcms::domain::collectionMilestone(25).xp, 50);
    EXPECT_EQ(dcms::domain::collectionMilestone(50).xp, 100);
    EXPECT_EQ(dcms::domain::collectionMilestone(75).xp, 150);
    EXPECT_TRUE(dcms::domain::collectionMilestone(75).decoration);
    EXPECT_EQ(dcms::domain::collectionMilestone(100).xp, 300);
    EXPECT_TRUE(dcms::domain::collectionMilestone(100).commemorativeEdition);
}

} // namespace
