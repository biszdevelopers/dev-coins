#include <gtest/gtest.h>

#include "domain/archive/PullEngine.h"

#include <stdexcept>
#include <string>
#include <vector>

namespace
{

dcms::domain::CardPool testPool()
{
    dcms::domain::CardPool pool;
    pool.cards.push_back({"common-a", dcms::domain::Rarity::Common, false});
    pool.cards.push_back({"common-b", dcms::domain::Rarity::Common, false});
    pool.cards.push_back({"uncommon-a", dcms::domain::Rarity::Uncommon, true});
    pool.cards.push_back({"uncommon-b", dcms::domain::Rarity::Uncommon, false});
    pool.cards.push_back({"rare-a", dcms::domain::Rarity::Rare, true});
    pool.cards.push_back({"rare-b", dcms::domain::Rarity::Rare, false});
    pool.cards.push_back({"epic-a", dcms::domain::Rarity::Epic, false});
    pool.cards.push_back({"epic-b", dcms::domain::Rarity::Epic, false});
    pool.cards.push_back({"legendary-a", dcms::domain::Rarity::Legendary, false});
    return pool;
}

class SequenceRandom
{
  public:
    explicit SequenceRandom(std::vector<std::uint64_t> values) : values_(std::move(values)) {}

    std::uint64_t operator()()
    {
        if (index_ >= values_.size())
            return values_.empty() ? 0 : values_.back();
        return values_[index_++];
    }

  private:
    std::vector<std::uint64_t> values_;
    std::size_t index_{0};
};

} // namespace

TEST(PullEngineTest, RejectsPoolsMissingAnAdvertisedRarity)
{
    dcms::domain::CardPool pool;
    pool.cards.push_back({"common", dcms::domain::Rarity::Common, false});
    EXPECT_THROW(dcms::domain::PullEngine::validatePool(pool), std::invalid_argument);
}

TEST(PullEngineTest, RejectsDuplicateCards)
{
    auto pool = testPool();
    pool.cards.push_back({"common-a", dcms::domain::Rarity::Common, false});
    EXPECT_THROW(dcms::domain::PullEngine::validatePool(pool), std::invalid_argument);
}

TEST(PullEngineTest, EighthRareCounterGuaranteesRareOrHigher)
{
    dcms::domain::PullState state;
    state.rareMisses = 7;
    SequenceRandom random({0, 0, 0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.guarantee, "RARE_PITY");
    EXPECT_GE(dcms::domain::rarityRank(outcome.rarity),
              dcms::domain::rarityRank(dcms::domain::Rarity::Rare));
    EXPECT_EQ(state.rareMisses, 0);
}

TEST(PullEngineTest, TwentyFifthEpicCounterGuaranteesEpicOrHigher)
{
    dcms::domain::PullState state;
    state.epicMisses = 24;
    SequenceRandom random({0, 0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.guarantee, "EPIC_PITY");
    EXPECT_GE(dcms::domain::rarityRank(outcome.rarity),
              dcms::domain::rarityRank(dcms::domain::Rarity::Epic));
    EXPECT_EQ(state.epicMisses, 0);
    EXPECT_EQ(state.rareMisses, 0);
}

TEST(PullEngineTest, SixtiethLegendaryCounterGuaranteesLegendary)
{
    dcms::domain::PullState state;
    state.legendaryMisses = 59;
    state.rareMisses = 7;
    state.epicMisses = 24;
    SequenceRandom random({0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.guarantee, "LEGENDARY_PITY");
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Legendary);
    EXPECT_EQ(state.legendaryMisses, 0);
}

TEST(PullEngineTest, NonQualifyingResultAdvancesEveryCounter)
{
    dcms::domain::PullState state;
    // Roll 0 selects Common; the featured roll is never reached.
    SequenceRandom random({0, 0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Common);
    EXPECT_EQ(state.rareMisses, 1);
    EXPECT_EQ(state.epicMisses, 1);
    EXPECT_EQ(state.legendaryMisses, 1);
}

TEST(PullEngineTest, RareResultResetsRareAndEpicCounters)
{
    dcms::domain::PullState state;
    state.rareMisses = 7;
    state.epicMisses = 3;
    state.legendaryMisses = 9;
    // First random picks the rarity inside the rare guarantee: roll 1300 is
    // past Rare (1300-1799 -> Epic) with a fresh roll.
    SequenceRandom random({1500, 1, 1});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Epic);
    EXPECT_EQ(state.rareMisses, 0);
    EXPECT_EQ(state.epicMisses, 0);
    EXPECT_EQ(state.legendaryMisses, 10);
}

TEST(PullEngineTest, FeaturedGuaranteeForcesFeaturedAtThatRarity)
{
    dcms::domain::PullState state;
    state.featuredPending[static_cast<int>(dcms::domain::Rarity::Rare)] = true;
    state.rareMisses = 7;
    SequenceRandom random({0, 0, 0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Rare);
    EXPECT_TRUE(outcome.featured);
    EXPECT_FALSE(state.featuredPending[static_cast<int>(dcms::domain::Rarity::Rare)]);
}

TEST(PullEngineTest, NonfeaturedResultActivatesTheSameRarityGuarantee)
{
    dcms::domain::PullState state;
    state.rareMisses = 7;
    // Rarity roll 0 -> Rare; featured roll 1 -> ordinary; index 0 -> rare-b.
    SequenceRandom random({0, 1, 0});
    const auto outcome =
        dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Rare);
    EXPECT_FALSE(outcome.featured);
    EXPECT_TRUE(state.featuredPending[static_cast<int>(dcms::domain::Rarity::Rare)]);
}

TEST(PullEngineTest, FeaturedResultClearsAnActiveGuarantee)
{
    dcms::domain::PullState state;
    state.featuredPending[static_cast<int>(dcms::domain::Rarity::Rare)] = true;
    state.rareMisses = 7;
    SequenceRandom random({0, 0, 0});
    dcms::domain::PullEngine::draw(testPool(), state, [&] { return random(); });
    EXPECT_FALSE(state.featuredPending[static_cast<int>(dcms::domain::Rarity::Rare)]);
}

TEST(PullEngineTest, PendingGuaranteeSurvivesWhenNoFeaturedCardExists)
{
    dcms::domain::CardPool pool = testPool();
    for (auto& card : pool.cards)
        if (card.rarity == dcms::domain::Rarity::Epic)
            card.featured = false;
    dcms::domain::PullState state;
    state.featuredPending[static_cast<int>(dcms::domain::Rarity::Epic)] = true;
    state.epicMisses = 24;
    SequenceRandom random({0, 1, 0});
    const auto outcome = dcms::domain::PullEngine::draw(pool, state, [&] { return random(); });
    EXPECT_EQ(outcome.rarity, dcms::domain::Rarity::Epic);
    EXPECT_TRUE(state.featuredPending[static_cast<int>(dcms::domain::Rarity::Epic)]);
}

TEST(PullEngineTest, LegendaryPityAnalysisMatchesPublishedFigures)
{
    const auto analysis = dcms::domain::analyzeLegendaryPity(0.01, 60);
    EXPECT_NEAR(analysis.legendaryProbabilityWithin, 0.4528, 0.001);
    EXPECT_NEAR(analysis.expectedPullsToLegendary, 45.28, 0.05);
}

TEST(PullEngineTest, InvalidPityInputsAreRejected)
{
    EXPECT_THROW(dcms::domain::analyzeLegendaryPity(0.0, 60), std::invalid_argument);
    EXPECT_THROW(dcms::domain::analyzeLegendaryPity(0.01, 0), std::invalid_argument);
}
