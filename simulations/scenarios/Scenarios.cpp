#include "simulations/scenarios/Scenarios.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace dcms::sim {
namespace {

std::vector<CommoditySeed> defaultCommodities()
{
    return {
        {"grain", "Grain", "staple", 1200, 300,
         CommodityCondition::Good},
        {"textile", "Textile", "craft", 3500, 180,
         CommodityCondition::Fair},
        {"tool", "Tool", "durable", 8000, 90,
         CommodityCondition::Worn},
    };
}

EconomyConfig baseConfig(const std::string& name,
                         const std::string& summary)
{
    EconomyConfig config;
    config.scenario = name;
    config.description = summary;
    config.seed = 2026;
    config.days = 180;
    config.initialAgents = 40;
    config.policy = MonetaryPolicy::FixedEnvelope;
    config.rewardDistribution = RewardDistribution::Equal;
    config.startingBalanceMinor = 150000;
    config.dailyIssuanceMinor = 5000;
    config.participationRate = 1.0;
    config.orderAggressiveness = 0.5;
    config.tradeFrequency = 0.35;
    config.demandMultiplier = 1.0;
    config.supplyMultiplier = 1.0;
    config.maxOrderQuantity = 4;
    config.commodities = defaultCommodities();
    return config;
}

ScenarioDefinition makeScenario(const std::string& name,
                                const std::string& summary)
{
    ScenarioDefinition definition;
    definition.name = name;
    definition.summary = summary;
    definition.config = baseConfig(name, summary);
    return definition;
}

}  // namespace

std::vector<ScenarioDefinition> buildScenarios()
{
    std::vector<ScenarioDefinition> scenarios;

    {
        auto scenario = makeScenario(
            "excessive_issuance",
            "High expansion issuance adds cash faster than the commodity "
            "base grows.");
        scenario.config.policy = MonetaryPolicy::Expansion;
        scenario.config.dailyIssuanceMinor = 20000;
        scenario.config.issuancePerMemberMinor = 500;
        scenario.config.rewardDistribution = RewardDistribution::Equal;
        scenario.config.orderAggressiveness = 0.60;
        scenario.config.tradeFrequency = 0.50;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "asset_scarcity",
            "Commodity stock is reduced, demand pressure is elevated and "
            "issuance contracts with retirement.");
        scenario.config.policy = MonetaryPolicy::Contraction;
        scenario.config.dailyIssuanceMinor = 5000;
        scenario.config.contractionTaper = 0.995;
        scenario.config.retirementRate = 0.02;
        scenario.config.demandMultiplier = 1.35;
        scenario.config.supplyMultiplier = 0.55;
        scenario.config.orderAggressiveness = 0.70;
        scenario.config.tradeFrequency = 0.45;
        scenario.config.commodities[0].stock = 120;
        scenario.config.commodities[1].stock = 72;
        scenario.config.commodities[2].stock = 36;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "inventory_expansion",
            "Commodity stock expands steadily while issuance stays fixed.");
        scenario.config.inventoryGrowthRate = 0.004;
        scenario.config.demandMultiplier = 1.0;
        scenario.config.supplyMultiplier = 1.15;
        scenario.config.tradeFrequency = 0.40;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "member_growth",
            "New members join periodically and expansion issuance scales "
            "with member count.");
        scenario.config.policy = MonetaryPolicy::Expansion;
        scenario.config.dailyIssuanceMinor = 5000;
        scenario.config.issuancePerMemberMinor = 250;
        scenario.config.memberGrowthEveryDays = 30;
        scenario.config.memberGrowthCount = 4;
        scenario.config.participationRate = 0.90;
        scenario.config.rewardDistribution = RewardDistribution::Equal;
        scenario.config.tradeFrequency = 0.35;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "low_participation",
            "Only a small share of members are active, so observations are "
            "often stale.");
        scenario.config.participationRate = 0.25;
        scenario.config.tradeFrequency = 0.40;
        scenario.config.orderAggressiveness = 0.35;
        scenario.config.maxOrderQuantity = 3;
        scenario.config.dailyIssuanceMinor = 3000;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "concentrated_holdings",
            "Initial balances, commodity holdings and rewards are skewed "
            "toward a small group.");
        scenario.config.rewardDistribution =
            RewardDistribution::Concentrated;
        scenario.config.wealthConcentration = 0.90;
        scenario.config.holdingsConcentration = 0.90;
        scenario.config.tradeFrequency = 0.30;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "artificial_volume",
            "High order frequency and order size produce a large trade count "
            "at tight quotes without a corresponding change in the real "
            "economy.");
        scenario.config.dailyIssuanceMinor = 5000;
        scenario.config.startingBalanceMinor = 250000;
        scenario.config.tradeFrequency = 0.95;
        scenario.config.orderAggressiveness = 0.10;
        scenario.config.maxOrderQuantity = 8;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "unequal_rewards",
            "The same daily envelope is concentrated on the top reward "
            "recipients.");
        scenario.config.dailyIssuanceMinor = 12000;
        scenario.config.rewardDistribution =
            RewardDistribution::Concentrated;
        scenario.config.wealthConcentration = 0.20;
        scenario.config.holdingsConcentration = 0.20;
        scenario.config.tradeFrequency = 0.35;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "demand_shock",
            "A temporary demand spike raises buy pressure and distorts the "
            "price observations.");
        scenario.config.demandMultiplier = 1.0;
        scenario.config.supplyMultiplier = 1.0;
        scenario.config.demandShockMultiplier = 4.0;
        scenario.config.shockStartDay = 75;
        scenario.config.shockDurationDays = 30;
        scenario.config.tradeFrequency = 0.40;
        scenarios.push_back(std::move(scenario));
    }
    {
        auto scenario = makeScenario(
            "supply_shock",
            "A temporary supply shortage makes sellers withhold units and "
            "raises the reference price.");
        scenario.config.demandMultiplier = 1.20;
        scenario.config.supplyMultiplier = 1.0;
        scenario.config.supplyShockMultiplier = 0.25;
        scenario.config.shockStartDay = 75;
        scenario.config.shockDurationDays = 30;
        scenario.config.tradeFrequency = 0.40;
        scenarios.push_back(std::move(scenario));
    }

    return scenarios;
}

bool findScenario(const std::string& name, ScenarioDefinition& out)
{
    for (auto scenario : buildScenarios())
    {
        if (scenario.name == name)
        {
            out = std::move(scenario);
            return true;
        }
    }
    return false;
}

std::vector<std::string> scenarioNames()
{
    std::vector<std::string> names;
    for (const auto& scenario : buildScenarios())
        names.push_back(scenario.name);
    return names;
}

}  // namespace dcms::sim
