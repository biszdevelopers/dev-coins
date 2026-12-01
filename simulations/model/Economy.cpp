#include "simulations/model/Economy.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "domain/index/PriceIndex.h"
#include "domain/market/MatchingEngine.h"
#include "simulations/core/Random.h"

namespace dcms::sim {
namespace {

double clampDouble(double value, double low, double high)
{
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

std::int64_t roundPositive(long double value)
{
    if (value < 1.0L)
        return 1;
    const long double maximum =
        static_cast<long double>(std::numeric_limits<MinorUnits>::max());
    if (value > maximum)
        return std::numeric_limits<MinorUnits>::max();
    return static_cast<MinorUnits>(std::llround(value));
}

MinorUnits checkedNotional(MinorUnits price, std::int64_t quantity)
{
    if (price <= 0 || quantity <= 0)
        throw std::runtime_error("trade price and quantity must be positive");
    if (price > std::numeric_limits<MinorUnits>::max() / quantity)
        throw std::runtime_error("trade notional overflow");
    return price * quantity;
}

// Integer largest-remainder allocation. Avoids floating point money.
std::vector<std::int64_t> allocateByWeights(
    std::int64_t amount,
    const std::vector<std::int64_t>& weights)
{
    std::vector<std::int64_t> shares(weights.size(), 0);
    if (amount <= 0 || weights.empty())
        return shares;

    std::int64_t totalWeight = 0;
    for (const std::int64_t weight : weights)
        totalWeight += std::max<std::int64_t>(1, weight);
    if (totalWeight <= 0)
        return shares;

    std::vector<std::pair<std::int64_t, std::size_t>> remainders;
    remainders.reserve(weights.size());
    std::int64_t allocated = 0;
    for (std::size_t i = 0; i < weights.size(); ++i)
    {
        const std::int64_t weight = std::max<std::int64_t>(1, weights[i]);
        const std::int64_t numerator = amount * weight;
        shares[i] = numerator / totalWeight;
        allocated += shares[i];
        remainders.emplace_back(numerator % totalWeight, i);
    }
    std::sort(remainders.begin(),
              remainders.end(),
              [](const auto& left, const auto& right) {
                  if (left.first != right.first)
                      return left.first > right.first;
                  return left.second < right.second;
              });
    const std::int64_t leftover = amount - allocated;
    for (std::int64_t i = 0; i < leftover; ++i)
        ++shares[remainders[static_cast<std::size_t>(i) %
                             remainders.size()]
                     .second];
    return shares;
}

std::vector<std::int64_t> concentrationWeights(int count,
                                               double concentration)
{
    std::vector<std::int64_t> weights(
        static_cast<std::size_t>(std::max(0, count)), 1);
    if (count <= 0 || concentration <= 0.0)
        return weights;
    const double bounded = clampDouble(concentration, 0.0, 1.0);
    const int topCount = std::max(1, count / 10);
    const std::int64_t topWeight = std::max<std::int64_t>(
        2, std::llround(1.0 + 19.0 * bounded));
    for (int i = 0; i < count; ++i)
    {
        weights[static_cast<std::size_t>(i)] =
            i < topCount ? topWeight : 1;
    }
    return weights;
}

MinorUnits priceFromOffset(MinorUnits reference, double offsetBps)
{
    long double factor = 1.0L +
                         static_cast<long double>(offsetBps) / 10000.0L;
    if (factor < 0.0001L)
        factor = 0.0001L;
    return roundPositive(static_cast<long double>(reference) * factor);
}

double medianValue(std::vector<std::int64_t> values)
{
    if (values.empty())
        return 0.0;
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1)
        return static_cast<double>(values[middle]);
    return (static_cast<double>(values[middle - 1]) +
            static_cast<double>(values[middle])) /
           2.0;
}

bool allParticipantsMissing(const std::vector<Agent>& agents)
{
    for (const auto& agent : agents)
    {
        if (agent.participating)
            return false;
    }
    return true;
}

}  // namespace

std::string toString(MonetaryPolicy policy)
{
    switch (policy)
    {
        case MonetaryPolicy::FixedEnvelope:
            return "FIXED_ENVELOPE";
        case MonetaryPolicy::Expansion:
            return "EXPANSION";
        case MonetaryPolicy::Contraction:
            return "CONTRACTION";
    }
    return "UNKNOWN";
}

std::string toString(RewardDistribution distribution)
{
    switch (distribution)
    {
        case RewardDistribution::Equal:
            return "EQUAL";
        case RewardDistribution::Concentrated:
            return "CONCENTRATED";
    }
    return "UNKNOWN";
}

std::string toString(CommodityCondition condition)
{
    switch (condition)
    {
        case CommodityCondition::Good:
            return "GOOD";
        case CommodityCondition::Fair:
            return "FAIR";
        case CommodityCondition::Worn:
            return "WORN";
    }
    return "UNKNOWN";
}

std::string toString(Confidence confidence)
{
    switch (confidence)
    {
        case Confidence::High:
            return "HIGH";
        case Confidence::Medium:
            return "MEDIUM";
        case Confidence::Low:
            return "LOW";
        case Confidence::Stale:
            return "STALE";
    }
    return "STALE";
}

double conditionFactor(CommodityCondition condition)
{
    switch (condition)
    {
        case CommodityCondition::Good:
            return 1.0;
        case CommodityCondition::Fair:
            return 0.85;
        case CommodityCondition::Worn:
            return 0.70;
    }
    return 1.0;
}

std::int64_t effectiveReferenceUsdCents(const Commodity& commodity)
{
    return static_cast<std::int64_t>(std::llround(
        static_cast<long double>(commodity.referenceUsdCents) *
        conditionFactor(commodity.condition)));
}

bool Economy::validateConfig(const EconomyConfig& config, std::string& error)
{
    const auto fail = [&error](const std::string& message) {
        error = message;
        return false;
    };

    if (config.scenario.empty())
        return fail("scenario name must not be empty");
    if (config.days < 1 || config.days > 10000)
        return fail("days must be between 1 and 10000");
    if (config.initialAgents < 1 || config.initialAgents > 10000)
        return fail("agents must be between 1 and 10000");
    if (config.startingBalanceMinor < 0)
        return fail("starting balance must not be negative");
    if (config.dailyIssuanceMinor < 0)
        return fail("daily issuance must not be negative");
    if (config.issuancePerMemberMinor < 0)
        return fail("issuance per member must not be negative");
    if (config.startingBalanceMinor > 0 &&
        config.initialAgents >
            std::numeric_limits<MinorUnits>::max() /
                config.startingBalanceMinor)
        return fail("initial supply overflows minor units");
    if (config.contractionTaper <= 0.0 || config.contractionTaper > 1.0)
        return fail("contraction taper must be in (0, 1]");
    if (config.retirementRate < 0.0 || config.retirementRate > 1.0)
        return fail("retirement rate must be in [0, 1]");
    if (config.participationRate < 0.0 || config.participationRate > 1.0)
        return fail("participation rate must be in [0, 1]");
    if (config.orderAggressiveness < 0.0 ||
        config.orderAggressiveness > 2.0)
        return fail("order aggressiveness must be in [0, 2]");
    if (config.tradeFrequency < 0.0 || config.tradeFrequency > 1.0)
        return fail("trade frequency must be in [0, 1]");
    if (config.demandMultiplier <= 0.0 || config.supplyMultiplier <= 0.0)
        return fail("demand and supply multipliers must be positive");
    if (config.demandShockMultiplier <= 0.0 ||
        config.supplyShockMultiplier <= 0.0)
        return fail("shock multipliers must be positive");
    if (config.shockStartDay < -1 || config.shockDurationDays < 0)
        return fail("shock start and duration are invalid");
    if ((config.shockStartDay >= 0) != (config.shockDurationDays > 0))
        return fail("shock start day and duration must be set together");
    if (config.memberGrowthEveryDays < 0 || config.memberGrowthCount < 0)
        return fail("member growth parameters must not be negative");
    if ((config.memberGrowthEveryDays == 0) !=
        (config.memberGrowthCount == 0))
        return fail("member growth interval and count must be set together");
    if (config.inventoryGrowthRate < 0.0)
        return fail("inventory growth rate must not be negative");
    if (config.wealthConcentration < 0.0 ||
        config.wealthConcentration > 1.0)
        return fail("wealth concentration must be in [0, 1]");
    if (config.holdingsConcentration < 0.0 ||
        config.holdingsConcentration > 1.0)
        return fail("holdings concentration must be in [0, 1]");
    if (config.maxOrderQuantity < 1 || config.maxOrderQuantity > 1000)
        return fail("max order quantity must be between 1 and 1000");
    if (config.observationMinTrades < 1 ||
        config.observationMinCategories < 1 ||
        config.observationMinTraders < 1)
        return fail("observation minimums must be positive");
    if (config.highMinTrades < 1 || config.highMinCategories < 1 ||
        config.highMinTraders < 1 || config.mediumMinTrades < 1 ||
        config.mediumMinCategories < 1 || config.mediumMinTraders < 1)
        return fail("confidence thresholds must be positive");
    if (config.commodities.empty())
        return fail("at least one commodity is required");

    std::set<std::string> ids;
    for (const auto& commodity : config.commodities)
    {
        if (commodity.id.empty())
            return fail("commodity id must not be empty");
        if (!ids.insert(commodity.id).second)
            return fail("duplicate commodity id: " + commodity.id);
        if (commodity.category.empty())
            return fail("commodity category must not be empty: " +
                        commodity.id);
        if (commodity.referenceUsdCents <= 0)
            return fail("commodity reference value must be positive: " +
                        commodity.id);
        if (commodity.stock <= 0)
            return fail("commodity stock must be positive: " + commodity.id);
    }
    return true;
}

Economy::Economy(EconomyConfig config)
    : config_(std::move(config)),
      rng_(deriveSeed(config_.seed, config_.scenario))
{
    initialize();
}

void Economy::initialize()
{
    agents_.clear();
    commodities_.clear();
    trades_.clear();
    daily_.clear();
    totalSupplyMinor_ = 0;
    dayIssuanceMinor_ = 0;
    dayRetirementsMinor_ = 0;
    lastDcpi_ = 1.0;
    basePrices_.clear();
    baseQuantities_.clear();
    baseCaptured_ = false;
    orderSequence_ = 0;
    nextAgentNumber_ = 0;

    for (const auto& seed : config_.commodities)
    {
        Commodity commodity;
        commodity.id = seed.id;
        commodity.name = seed.name;
        commodity.category = seed.category;
        commodity.referenceUsdCents = seed.referenceUsdCents;
        commodity.condition = seed.condition;
        commodity.stock = seed.stock;
        commodity.day0Stock = seed.stock;
        commodity.referencePriceMinor = effectiveReferenceUsdCents(commodity);
        commodity.day0ReferencePriceMinor = commodity.referencePriceMinor;
        commodities_.push_back(std::move(commodity));
    }

    createAgents(config_.initialAgents, true);
    for (std::size_t i = 0; i < commodities_.size(); ++i)
        allocateInitialHoldings(static_cast<int>(i), commodities_[i].stock);

    for (const auto& agent : agents_)
        totalSupplyMinor_ += agent.balance;
    assert(totalSupplyMinor_ ==
           config_.startingBalanceMinor * config_.initialAgents);
}

void Economy::createAgents(int count, bool grantStartingBalance)
{
    if (count <= 0)
        return;

    const int startIndex = static_cast<int>(agents_.size());
    agents_.reserve(agents_.size() + static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
    {
        Agent agent;
        std::ostringstream id;
        id << "agent-" << std::setw(3) << std::setfill('0')
           << nextAgentNumber_++;
        agent.id = id.str();
        agent.savingsPropensity =
            clampDouble(rng_.uniform(0.10, 0.65), 0.0, 1.0);
        agent.spendingPropensity = 1.0 - agent.savingsPropensity;
        agent.earningFrequency =
            clampDouble(rng_.uniform(0.35, 0.95), 0.0, 1.0);
        agent.tradeFrequency = clampDouble(
            config_.tradeFrequency * rng_.uniform(0.6, 1.4), 0.0, 1.0);
        agent.riskTolerance =
            clampDouble(rng_.uniform(0.10, 0.90), 0.0, 1.0);
        agent.participating = rng_.chance(config_.participationRate);
        agent.holdings.assign(commodities_.size(), 0);
        agent.reservedUnits.assign(commodities_.size(), 0);
        agents_.push_back(std::move(agent));
    }

    if (grantStartingBalance)
    {
        const auto weights =
            concentrationWeights(count, config_.wealthConcentration);
        const MinorUnits total =
            config_.startingBalanceMinor * static_cast<MinorUnits>(count);
        const auto shares = allocateByWeights(total, weights);
        for (int i = 0; i < count; ++i)
        {
            Agent& agent =
                agents_[static_cast<std::size_t>(startIndex + i)];
            agent.balance = shares[static_cast<std::size_t>(i)];
            agent.initialBalance = agent.balance;
        }
    }

    if (!agents_.empty() && allParticipantsMissing(agents_))
        agents_.front().participating = true;
}

void Economy::allocateInitialHoldings(int commodityIndex,
                                      std::int64_t stock)
{
    if (commodityIndex < 0 ||
        commodityIndex >= static_cast<int>(commodities_.size()))
        return;
    const auto weights = concentrationWeights(
        static_cast<int>(agents_.size()), config_.holdingsConcentration);
    const auto shares = allocateByWeights(stock, weights);
    for (std::size_t i = 0; i < agents_.size(); ++i)
        agents_[i].holdings[static_cast<std::size_t>(commodityIndex)] =
            shares[i];
}

SimulationResult Economy::run()
{
    for (int day = 0; day < config_.days; ++day)
    {
        applyMemberGrowth(day);
        applyInventoryGrowth(day);
        updateReferencePrices(day);

        resetDayStats();
        issueRewards(day);

        const std::size_t tradeStart = trades_.size();
        std::vector<std::vector<BookOrder>> books(commodities_.size());
        generateOrders(day, books);
        for (std::size_t i = 0; i < books.size(); ++i)
            matchCommodityOrders(day, static_cast<int>(i), books[i]);

        validateDailyInvariants(day);
        blendReferencePricesFromTrades();
        daily_.push_back(computeDailyMetrics(day, tradeStart));
    }

    SimulationResult result;
    result.config = config_;
    result.agents = agents_;
    result.commodities = commodities_;
    result.trades = trades_;
    result.daily = daily_;
    result.aggregate = computeAggregateMetrics();
    return result;
}

void Economy::applyMemberGrowth(int day)
{
    if (config_.memberGrowthEveryDays <= 0 ||
        config_.memberGrowthCount <= 0)
        return;
    if (day <= 0 || day % config_.memberGrowthEveryDays != 0)
        return;
    createAgents(config_.memberGrowthCount, false);
}

void Economy::applyInventoryGrowth(int day)
{
    if (config_.inventoryGrowthRate <= 0.0)
        return;

    for (std::size_t i = 0; i < commodities_.size(); ++i)
    {
        Commodity& commodity = commodities_[i];
        const long double factor = std::pow(
            1.0L + static_cast<long double>(config_.inventoryGrowthRate),
            static_cast<long double>(day + 1));
        const std::int64_t target = static_cast<std::int64_t>(
            std::floor(static_cast<long double>(commodity.day0Stock) *
                       factor));
        if (target <= commodity.stock)
            continue;

        const std::int64_t added = target - commodity.stock;
        commodity.stock = target;
        const auto weights = concentrationWeights(
            static_cast<int>(agents_.size()), 0.0);
        const auto shares = allocateByWeights(added, weights);
        for (std::size_t agentIndex = 0; agentIndex < agents_.size();
             ++agentIndex)
            agents_[agentIndex].holdings[i] += shares[agentIndex];
    }
}

bool Economy::isShockDay(int day) const
{
    if (config_.shockStartDay < 0 || config_.shockDurationDays <= 0)
        return false;
    return day >= config_.shockStartDay &&
           day < config_.shockStartDay + config_.shockDurationDays;
}

double Economy::effectiveDemand(int day) const
{
    double demand = config_.demandMultiplier;
    if (isShockDay(day))
        demand *= config_.demandShockMultiplier;
    return std::max(0.05, demand);
}

double Economy::effectiveSupply(int day) const
{
    double supply = config_.supplyMultiplier;
    if (isShockDay(day))
        supply *= config_.supplyShockMultiplier;
    return std::max(0.05, supply);
}

void Economy::updateReferencePrices(int day)
{
    const double demand = effectiveDemand(day);
    const double supply = effectiveSupply(day);
    double drift = (demand - supply) * 0.004;
    drift -= config_.inventoryGrowthRate * 0.5;

    for (auto& commodity : commodities_)
    {
        const double noise = rng_.uniform(-0.002, 0.002);
        const double factor = std::max(0.10, 1.0 + drift + noise);
        commodity.referencePriceMinor = roundPositive(
            static_cast<long double>(commodity.referencePriceMinor) *
            factor);
    }
}

void Economy::blendReferencePricesFromTrades()
{
    for (auto& commodity : commodities_)
    {
        if (commodity.dayTradeQuantity <= 0)
            continue;
        const long double vwap =
            static_cast<long double>(commodity.dayTradeNotional) /
            static_cast<long double>(commodity.dayTradeQuantity);
        const long double blended =
            static_cast<long double>(commodity.referencePriceMinor) * 0.7L +
            vwap * 0.3L;
        commodity.referencePriceMinor = roundPositive(blended);
    }
}

void Economy::resetDayStats()
{
    dayIssuanceMinor_ = 0;
    dayRetirementsMinor_ = 0;
    for (auto& commodity : commodities_)
    {
        commodity.dayTradeQuantity = 0;
        commodity.dayTradeNotional = 0;
    }
}

void Economy::issueRewards(int day)
{
    const int members = static_cast<int>(agents_.size());
    const std::int64_t gross = grossIssuanceForDay(day, members);
    if (gross <= 0)
        return;

    std::vector<std::size_t> eligible;
    for (std::size_t i = 0; i < agents_.size(); ++i)
    {
        if (agents_[i].participating &&
            rng_.chance(agents_[i].earningFrequency))
            eligible.push_back(i);
    }
    if (eligible.empty())
    {
        for (std::size_t i = 0; i < agents_.size(); ++i)
        {
            if (agents_[i].participating)
                eligible.push_back(i);
        }
    }
    if (eligible.empty())
        return;

    std::int64_t retired = static_cast<std::int64_t>(std::llround(
        static_cast<long double>(gross) * config_.retirementRate));
    retired = std::max<std::int64_t>(0, std::min(retired, gross));
    const std::int64_t net = gross - retired;

    std::vector<std::int64_t> weights(eligible.size(), 1);
    if (config_.rewardDistribution == RewardDistribution::Concentrated)
    {
        const std::size_t top =
            std::max<std::size_t>(1, (eligible.size() + 4) / 5);
        for (std::size_t i = 0; i < eligible.size(); ++i)
            weights[i] = i < top ? 8 : 1;
    }

    const auto shares = allocateByWeights(net, weights);
    for (std::size_t i = 0; i < eligible.size(); ++i)
    {
        Agent& agent = agents_[eligible[i]];
        agent.balance += shares[i];
        agent.cumulativeRewards += shares[i];
    }

    totalSupplyMinor_ += net;
    dayIssuanceMinor_ = gross;
    dayRetirementsMinor_ = retired;
}

std::int64_t Economy::grossIssuanceForDay(int day, int members) const
{
    long double gross = 0.0L;
    switch (config_.policy)
    {
        case MonetaryPolicy::FixedEnvelope:
            gross = static_cast<long double>(config_.dailyIssuanceMinor);
            break;
        case MonetaryPolicy::Expansion:
            gross = static_cast<long double>(config_.dailyIssuanceMinor) +
                    static_cast<long double>(config_.issuancePerMemberMinor) *
                        static_cast<long double>(members);
            break;
        case MonetaryPolicy::Contraction:
            gross = static_cast<long double>(config_.dailyIssuanceMinor) *
                    std::pow(static_cast<long double>(
                                 config_.contractionTaper),
                             static_cast<long double>(day));
            break;
    }
    if (gross <= 0.0L)
        return 0;
    if (gross >
        static_cast<long double>(std::numeric_limits<MinorUnits>::max()))
        throw std::runtime_error("daily issuance overflow");
    return static_cast<std::int64_t>(std::llround(gross));
}

void Economy::generateOrders(
    int day,
    std::vector<std::vector<BookOrder>>& books)
{
    if (commodities_.empty())
        return;

    const double demand = effectiveDemand(day);
    const double supply = effectiveSupply(day);
    const double buyProbability = clampDouble(
        0.5 + 0.25 * (demand - supply), 0.10, 0.90);

    for (std::size_t agentIndex = 0; agentIndex < agents_.size();
         ++agentIndex)
    {
        Agent& agent = agents_[agentIndex];
        if (!agent.participating ||
            !rng_.chance(agent.tradeFrequency))
            continue;

        const int orderCount = rng_.chance(0.35) ? 2 : 1;
        for (int orderNumber = 0; orderNumber < orderCount; ++orderNumber)
        {
            const std::size_t commodityIndex =
                rng_.index(commodities_.size());
            Commodity& commodity = commodities_[commodityIndex];
            const bool canSell = agent.holdings[commodityIndex] > 0;
            const bool canBuy = agent.balance > 0;
            if (!canSell && !canBuy)
                continue;

            bool buy = true;
            if (!canSell)
                buy = true;
            else if (!canBuy)
                buy = false;
            else
                buy = rng_.chance(buyProbability);

            const std::int64_t desired = rng_.nextInt(
                1, config_.maxOrderQuantity);
            const double quantityScale =
                std::sqrt(buy ? demand : supply);
            std::int64_t scaled = static_cast<std::int64_t>(
                std::llround(static_cast<double>(desired) * quantityScale));
            if (scaled < 1)
                scaled = 1;

            const double aggression =
                config_.orderAggressiveness *
                (0.4 + 0.6 * agent.riskTolerance);
            const double pressureBps = (demand - supply) * 40.0;

            if (buy)
            {
                double offsetBps = rng_.uniform(
                    -80.0, 40.0 + aggression * 260.0);
                offsetBps = clampDouble(offsetBps + pressureBps,
                                        -500.0, 500.0);
                const MinorUnits price = priceFromOffset(
                    commodity.referencePriceMinor, offsetBps);

                MinorUnits budget = static_cast<MinorUnits>(std::llround(
                    static_cast<long double>(agent.balance) *
                    (0.25L + 0.75L *
                                 static_cast<long double>(
                                     agent.spendingPropensity))));
                if (budget < price)
                    budget = agent.balance;
                std::int64_t quantity = std::min(
                    scaled, budget / price);
                if (quantity <= 0)
                    continue;
                if (quantity > agent.balance / price)
                    quantity = agent.balance / price;
                if (quantity <= 0)
                    continue;
                const MinorUnits cost = checkedNotional(price, quantity);
                if (cost > agent.balance)
                    continue;

                agent.balance -= cost;
                agent.reservedCash += cost;

                ++orderSequence_;
                BookOrder order;
                order.id = orderId(day, orderSequence_);
                order.agentIndex = static_cast<int>(agentIndex);
                order.side = OrderSide::Buy;
                order.commodityIndex = static_cast<int>(commodityIndex);
                order.price = price;
                order.remaining = quantity;
                order.sequence = orderSequence_;
                books[commodityIndex].push_back(std::move(order));
            }
            else
            {
                double offsetBps = rng_.uniform(
                    -40.0 - aggression * 260.0, 80.0);
                offsetBps = clampDouble(offsetBps + pressureBps,
                                        -500.0, 500.0);
                const MinorUnits price = priceFromOffset(
                    commodity.referencePriceMinor, offsetBps);

                std::int64_t available = static_cast<std::int64_t>(
                    std::llround(
                        static_cast<long double>(
                            agent.holdings[commodityIndex]) *
                        (0.30L +
                         0.70L *
                             (1.0L - static_cast<long double>(
                                          agent.savingsPropensity)))));
                if (available < 1)
                    available = 1;
                available = std::min(
                    available, agent.holdings[commodityIndex]);
                const std::int64_t quantity =
                    std::min(scaled, available);
                if (quantity <= 0)
                    continue;

                agent.holdings[commodityIndex] -= quantity;
                agent.reservedUnits[commodityIndex] += quantity;

                ++orderSequence_;
                BookOrder order;
                order.id = orderId(day, orderSequence_);
                order.agentIndex = static_cast<int>(agentIndex);
                order.side = OrderSide::Sell;
                order.commodityIndex = static_cast<int>(commodityIndex);
                order.price = price;
                order.remaining = quantity;
                order.sequence = orderSequence_;
                books[commodityIndex].push_back(std::move(order));
            }
        }
    }
}

void Economy::matchCommodityOrders(
    int day,
    int commodityIndex,
    std::vector<BookOrder>& incomingOrders)
{
    std::sort(incomingOrders.begin(),
              incomingOrders.end(),
              [](const BookOrder& left, const BookOrder& right) {
                  return left.sequence < right.sequence;
              });

    std::vector<BookOrder> restingBuys;
    std::vector<BookOrder> restingSells;

    for (BookOrder& incoming : incomingOrders)
    {
        if (incoming.remaining <= 0)
            continue;

        std::vector<BookOrder>& restingBook =
            incoming.side == OrderSide::Buy ? restingSells : restingBuys;
        std::vector<dcms::domain::RestingOrder> snapshot;
        snapshot.reserve(restingBook.size());
        for (const auto& order : restingBook)
        {
            snapshot.push_back({order.id,
                                agents_[static_cast<std::size_t>(
                                           order.agentIndex)]
                                    .id,
                                order.price,
                                order.remaining});
        }

        const auto fills = dcms::domain::matchIncomingOrder(
            incoming.side == OrderSide::Buy,
            incoming.price,
            incoming.remaining,
            agents_[static_cast<std::size_t>(incoming.agentIndex)].id,
            snapshot);

        for (const auto& fill : fills)
        {
            auto match = std::find_if(
                restingBook.begin(),
                restingBook.end(),
                [&fill](const BookOrder& order) {
                    return order.id == fill.restingOrderId;
                });
            if (match == restingBook.end())
                throw std::runtime_error("matching engine returned an unknown "
                                         "resting order");
            settleFill(day, incoming, *match, fill.price, fill.quantity);
        }
        restingBook.erase(
            std::remove_if(restingBook.begin(),
                           restingBook.end(),
                           [](const BookOrder& order) {
                               return order.remaining <= 0;
                           }),
            restingBook.end());

        if (incoming.remaining <= 0)
            continue;

        if (incoming.side == OrderSide::Buy)
        {
            restingBuys.push_back(incoming);
            std::sort(restingBuys.begin(),
                      restingBuys.end(),
                      [](const BookOrder& left, const BookOrder& right) {
                          if (left.price != right.price)
                              return left.price > right.price;
                          return left.sequence < right.sequence;
                      });
        }
        else
        {
            restingSells.push_back(incoming);
            std::sort(restingSells.begin(),
                      restingSells.end(),
                      [](const BookOrder& left, const BookOrder& right) {
                          if (left.price != right.price)
                              return left.price < right.price;
                          return left.sequence < right.sequence;
                      });
        }
    }

    cancelBook(commodityIndex, restingBuys);
    cancelBook(commodityIndex, restingSells);
}

void Economy::settleFill(int day,
                         BookOrder& incoming,
                         BookOrder& resting,
                         MinorUnits price,
                         std::int64_t quantity)
{
    if (quantity <= 0 || quantity > incoming.remaining ||
        quantity > resting.remaining)
        throw std::runtime_error("invalid fill quantity");
    if (incoming.agentIndex == resting.agentIndex)
        throw std::runtime_error("self trade detected");
    if (incoming.commodityIndex != resting.commodityIndex)
        throw std::runtime_error("fill across commodities");

    BookOrder& buyOrder =
        incoming.side == OrderSide::Buy ? incoming : resting;
    BookOrder& sellOrder =
        incoming.side == OrderSide::Buy ? resting : incoming;
    if (buyOrder.price < price)
        throw std::runtime_error("buy limit below execution price");
    if (sellOrder.price > price)
        throw std::runtime_error("sell limit above execution price");

    Agent& buyer =
        agents_[static_cast<std::size_t>(buyOrder.agentIndex)];
    Agent& seller =
        agents_[static_cast<std::size_t>(sellOrder.agentIndex)];
    const std::size_t commodityIndex =
        static_cast<std::size_t>(incoming.commodityIndex);

    const MinorUnits notional = checkedNotional(price, quantity);
    const MinorUnits reservedForFill =
        checkedNotional(buyOrder.price, quantity);
    if (buyer.reservedCash < reservedForFill)
        throw std::runtime_error("buyer reservation is insufficient");
    if (seller.reservedUnits[commodityIndex] < quantity)
        throw std::runtime_error("seller reservation is insufficient");

    buyer.reservedCash -= reservedForFill;
    buyer.balance += (buyOrder.price - price) * quantity;
    buyer.holdings[commodityIndex] += quantity;

    seller.reservedUnits[commodityIndex] -= quantity;
    seller.balance += notional;

    incoming.remaining -= quantity;
    resting.remaining -= quantity;

    Commodity& commodity = commodities_[commodityIndex];
    Trade trade;
    trade.day = day;
    trade.commodityIndex = incoming.commodityIndex;
    trade.commodityId = commodity.id;
    trade.buyerId = buyer.id;
    trade.sellerId = seller.id;
    trade.priceMinor = price;
    trade.quantity = quantity;
    trade.notionalMinor = notional;
    trade.referenceUsdCents = effectiveReferenceUsdCents(commodity);
    trades_.push_back(std::move(trade));

    commodity.dayTradeQuantity += quantity;
    commodity.dayTradeNotional += notional;
    commodity.cumulativeTradeQuantity += quantity;
    commodity.lastTradePriceMinor = price;
}

void Economy::cancelBook(int commodityIndex, std::vector<BookOrder>& book)
{
    for (auto& order : book)
    {
        if (order.remaining <= 0)
            continue;
        Agent& agent =
            agents_[static_cast<std::size_t>(order.agentIndex)];
        if (order.side == OrderSide::Buy)
        {
            const MinorUnits refund =
                checkedNotional(order.price, order.remaining);
            if (agent.reservedCash < refund)
                throw std::runtime_error("cannot refund unreserved cash");
            agent.reservedCash -= refund;
            agent.balance += refund;
        }
        else
        {
            const std::size_t index =
                static_cast<std::size_t>(commodityIndex);
            if (agent.reservedUnits[index] < order.remaining)
                throw std::runtime_error("cannot release unreserved units");
            agent.reservedUnits[index] -= order.remaining;
            agent.holdings[index] += order.remaining;
        }
        order.remaining = 0;
    }
    book.clear();
}

void Economy::validateDailyInvariants(int day)
{
    MinorUnits balanceSum = 0;
    const MinorUnits maximum =
        std::numeric_limits<MinorUnits>::max();
    for (const auto& agent : agents_)
    {
        if (agent.balance < 0)
            throw std::runtime_error("negative agent balance");
        if (agent.reservedCash != 0)
            throw std::runtime_error("reserved cash survived order cancel");
        if (agent.balance > maximum - balanceSum)
            throw std::runtime_error("balance sum overflow");
        balanceSum += agent.balance;
        for (const auto quantity : agent.holdings)
        {
            if (quantity < 0)
                throw std::runtime_error("negative commodity holding");
        }
        for (const auto quantity : agent.reservedUnits)
        {
            if (quantity != 0)
                throw std::runtime_error(
                    "reserved units survived order cancel");
        }
    }
    if (balanceSum != totalSupplyMinor_)
    {
        std::ostringstream message;
        message << "ledger mismatch on day " << day << ": balances "
                << balanceSum << " versus supply " << totalSupplyMinor_;
        throw std::runtime_error(message.str());
    }

    for (std::size_t commodityIndex = 0;
         commodityIndex < commodities_.size();
         ++commodityIndex)
    {
        std::int64_t holdingSum = 0;
        for (const auto& agent : agents_)
            holdingSum += agent.holdings[commodityIndex];
        if (holdingSum != commodities_[commodityIndex].stock)
        {
            std::ostringstream message;
            message << "commodity " << commodities_[commodityIndex].id
                    << " mismatch on day " << day << ": holdings "
                    << holdingSum << " versus stock "
                    << commodities_[commodityIndex].stock;
            throw std::runtime_error(message.str());
        }
    }

    assert(balanceSum == totalSupplyMinor_);
}

DailyMetrics Economy::computeDailyMetrics(int day,
                                          std::size_t tradeStart)
{
    DailyMetrics metrics;
    metrics.day = day;
    metrics.members = static_cast<int>(agents_.size());
    for (const auto& agent : agents_)
    {
        if (agent.participating)
            ++metrics.activeMembers;
    }

    metrics.issuanceMinor = dayIssuanceMinor_;
    metrics.retirementsMinor = dayRetirementsMinor_;
    metrics.outstandingSupplyMinor = totalSupplyMinor_;
    for (const auto& agent : agents_)
    {
        if (agent.participating)
            metrics.circulatingSupplyMinor += agent.balance;
    }

    std::vector<std::int64_t> prices;
    std::vector<dcms::domain::WeightedObservation> observations;
    std::set<std::string> categories;
    std::set<std::string> traders;
    for (std::size_t i = tradeStart; i < trades_.size(); ++i)
    {
        const Trade& trade = trades_[i];
        ++metrics.tradeCount;
        metrics.tradeQuantity += trade.quantity;
        metrics.tradeNotionalMinor += trade.notionalMinor;
        prices.push_back(trade.priceMinor);
        categories.insert(
            commodities_[static_cast<std::size_t>(trade.commodityIndex)]
                .category);
        traders.insert(trade.buyerId);
        traders.insert(trade.sellerId);

        dcms::domain::WeightedObservation observation;
        observation.ratio =
            static_cast<double>(trade.referenceUsdCents) /
            static_cast<double>(trade.priceMinor);
        observation.weight = static_cast<double>(trade.quantity);
        observations.push_back(observation);
    }

    if (metrics.tradeQuantity > 0)
    {
        metrics.vwapMinor =
            static_cast<double>(metrics.tradeNotionalMinor) /
            static_cast<double>(metrics.tradeQuantity);
    }
    metrics.medianPriceMinor = medianValue(prices);
    metrics.tradingAgents = static_cast<int>(traders.size());
    metrics.categoriesTraded = static_cast<int>(categories.size());
    metrics.participationRate =
        metrics.members > 0
            ? static_cast<double>(metrics.tradingAgents) /
                  static_cast<double>(metrics.members)
            : 0.0;

    if (!observations.empty())
    {
        metrics.dcpiUsdPerDc =
            dcms::domain::weightedMedian(observations);
        lastDcpi_ = metrics.dcpiUsdPerDc;
    }
    else
    {
        metrics.dcpiUsdPerDc = lastDcpi_;
    }
    metrics.dcpiObservations = metrics.tradeCount;

    metrics.stale =
        metrics.tradeCount < config_.observationMinTrades ||
        metrics.categoriesTraded < config_.observationMinCategories ||
        metrics.tradingAgents < config_.observationMinTraders;
    if (metrics.stale)
        metrics.confidence = Confidence::Stale;
    else if (metrics.tradeCount >= config_.highMinTrades &&
             metrics.categoriesTraded >= config_.highMinCategories &&
             metrics.tradingAgents >= config_.highMinTraders)
        metrics.confidence = Confidence::High;
    else if (metrics.tradeCount >= config_.mediumMinTrades &&
             metrics.categoriesTraded >= config_.mediumMinCategories &&
             metrics.tradingAgents >= config_.mediumMinTraders)
        metrics.confidence = Confidence::Medium;
    else
        metrics.confidence = Confidence::Low;

    const auto representativePrice = [](const Commodity& commodity) {
        if (commodity.dayTradeQuantity > 0)
            return static_cast<double>(commodity.dayTradeNotional) /
                   static_cast<double>(commodity.dayTradeQuantity);
        if (commodity.lastTradePriceMinor > 0)
            return static_cast<double>(commodity.lastTradePriceMinor);
        return static_cast<double>(commodity.referencePriceMinor);
    };

    if (!baseCaptured_)
    {
        basePrices_.clear();
        baseQuantities_.clear();
        for (const auto& commodity : commodities_)
        {
            basePrices_.push_back(representativePrice(commodity));
            baseQuantities_.push_back(
                static_cast<double>(commodity.stock));
        }
        baseCaptured_ = true;
        metrics.fisherIndex = 1.0;
    }
    else
    {
        dcms::domain::FisherIndexInput input;
        input.basePrices = basePrices_;
        input.baseQuantities = baseQuantities_;
        input.currentQuantities.reserve(commodities_.size());
        input.currentPrices.reserve(commodities_.size());
        for (const auto& commodity : commodities_)
        {
            input.currentPrices.push_back(
                representativePrice(commodity));
            input.currentQuantities.push_back(
                static_cast<double>(commodity.stock));
        }
        metrics.fisherIndex =
            dcms::domain::fisherIdealIndex(input);
    }

    std::vector<long double> wealth;
    wealth.reserve(agents_.size());
    long double totalWealth = 0.0L;
    for (const auto& agent : agents_)
    {
        const long double value = agentWealthMinor(agent);
        if (value < 0.0L)
            throw std::runtime_error("negative agent wealth");
        wealth.push_back(value);
        totalWealth += value;
    }
    if (totalWealth > 0.0L && !wealth.empty())
    {
        std::sort(wealth.begin(), wealth.end());
        long double weighted = 0.0L;
        for (std::size_t i = 0; i < wealth.size(); ++i)
            weighted += static_cast<long double>(i + 1) * wealth[i];
        const long double n = static_cast<long double>(wealth.size());
        long double gini =
            (2.0L * weighted) / (n * totalWealth) - (n + 1.0L) / n;
        gini = std::max(0.0L, std::min(1.0L, gini));
        metrics.gini = static_cast<double>(gini);

        long double hhi = 0.0L;
        for (const long double value : wealth)
        {
            const long double share = value / totalWealth;
            hhi += share * share;
        }
        metrics.hhi = static_cast<double>(hhi * 10000.0L);
        metrics.hhi = clampDouble(metrics.hhi, 0.0, 10000.0);
    }

    if (metrics.circulatingSupplyMinor > 0)
    {
        metrics.velocity =
            static_cast<double>(metrics.tradeNotionalMinor) /
            static_cast<double>(metrics.circulatingSupplyMinor);
    }

    return metrics;
}

AggregateMetrics Economy::computeAggregateMetrics() const
{
    AggregateMetrics aggregate;
    aggregate.days = static_cast<int>(daily_.size());
    if (daily_.empty())
        return aggregate;

    long double velocitySum = 0.0L;
    long double participationSum = 0.0L;
    long double dcpiSum = 0.0L;
    long double medianSum = 0.0L;
    for (const auto& day : daily_)
    {
        aggregate.totalIssuanceMinor += day.issuanceMinor;
        aggregate.totalRetirementsMinor += day.retirementsMinor;
        aggregate.totalTrades += day.tradeCount;
        aggregate.totalTradeQuantity += day.tradeQuantity;
        aggregate.totalTradeNotionalMinor += day.tradeNotionalMinor;
        velocitySum += static_cast<long double>(day.velocity);
        participationSum +=
            static_cast<long double>(day.participationRate);
        dcpiSum += static_cast<long double>(day.dcpiUsdPerDc);
        medianSum += static_cast<long double>(day.medianPriceMinor);
        if (day.stale)
            ++aggregate.staleDays;
        switch (day.confidence)
        {
            case Confidence::High:
                ++aggregate.highConfidenceDays;
                break;
            case Confidence::Medium:
                ++aggregate.mediumConfidenceDays;
                break;
            case Confidence::Low:
                ++aggregate.lowConfidenceDays;
                break;
            case Confidence::Stale:
                ++aggregate.staleConfidenceDays;
                break;
        }
    }

    const long double dayCount =
        static_cast<long double>(daily_.size());
    aggregate.averageVelocity =
        static_cast<double>(velocitySum / dayCount);
    aggregate.averageParticipation =
        static_cast<double>(participationSum / dayCount);
    aggregate.averageDcpi =
        static_cast<double>(dcpiSum / dayCount);
    aggregate.averageMedianPriceMinor =
        static_cast<double>(medianSum / dayCount);
    aggregate.averageDailyTrades =
        static_cast<double>(aggregate.totalTrades) /
        static_cast<double>(daily_.size());
    if (aggregate.totalTradeQuantity > 0)
    {
        aggregate.aggregateVwapMinor =
            static_cast<double>(aggregate.totalTradeNotionalMinor) /
            static_cast<double>(aggregate.totalTradeQuantity);
    }

    const DailyMetrics& last = daily_.back();
    aggregate.finalOutstandingSupplyMinor =
        last.outstandingSupplyMinor;
    aggregate.finalCirculatingSupplyMinor =
        last.circulatingSupplyMinor;
    aggregate.finalDcpi = last.dcpiUsdPerDc;
    aggregate.finalFisher = last.fisherIndex;
    aggregate.finalGini = last.gini;
    aggregate.finalHhi = last.hhi;
    aggregate.finalConfidence = last.confidence;
    if (daily_.front().dcpiUsdPerDc > 0.0)
    {
        aggregate.dcpiChangePct =
            (aggregate.finalDcpi / daily_.front().dcpiUsdPerDc - 1.0) *
            100.0;
    }
    return aggregate;
}

long double Economy::agentWealthMinor(const Agent& agent) const
{
    long double wealth =
        static_cast<long double>(agent.balance) +
        static_cast<long double>(agent.reservedCash);
    for (std::size_t i = 0; i < commodities_.size(); ++i)
    {
        const std::int64_t units =
            agent.holdings[i] + agent.reservedUnits[i];
        wealth += static_cast<long double>(units) *
                  static_cast<long double>(
                      commodities_[i].referencePriceMinor);
    }
    return wealth;
}

std::string Economy::orderId(int day, std::uint64_t sequence) const
{
    return "O-" + std::to_string(day) + "-" +
           std::to_string(sequence);
}

std::string deterministicSignature(const SimulationResult& result)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(17);
    out << result.config.scenario << '|' << result.config.seed << '|'
        << result.config.days << '|' << result.config.initialAgents << '|';

    for (const auto& day : result.daily)
    {
        out << day.day << ',' << day.members << ',' << day.activeMembers
            << ',' << day.issuanceMinor << ',' << day.retirementsMinor
            << ',' << day.outstandingSupplyMinor << ','
            << day.circulatingSupplyMinor << ',' << day.tradeCount << ','
            << day.tradeQuantity << ',' << day.tradeNotionalMinor << ','
            << day.vwapMinor << ',' << day.dcpiUsdPerDc << ','
            << day.fisherIndex << ',' << day.velocity << ','
            << day.gini << ',' << day.hhi << ',' << day.tradingAgents
            << ',' << day.participationRate << ','
            << day.medianPriceMinor << ',' << day.categoriesTraded
            << ',' << day.dcpiObservations << ','
            << (day.stale ? 1 : 0) << ','
            << static_cast<int>(day.confidence) << ';';
    }
    for (const auto& trade : result.trades)
    {
        out << trade.day << ',' << trade.commodityId << ','
            << trade.buyerId << ',' << trade.sellerId << ','
            << trade.priceMinor << ',' << trade.quantity << ','
            << trade.notionalMinor << ';';
    }
    for (const auto& agent : result.agents)
    {
        out << agent.id << ',' << agent.initialBalance << ','
            << agent.balance << ',' << agent.reservedCash << ','
            << agent.cumulativeRewards << ','
            << (agent.participating ? 1 : 0);
        for (const auto quantity : agent.holdings)
            out << ',' << quantity;
        for (const auto quantity : agent.reservedUnits)
            out << ',' << quantity;
        out << ';';
    }
    for (const auto& commodity : result.commodities)
    {
        out << commodity.id << ',' << commodity.stock << ','
            << commodity.referencePriceMinor << ','
            << commodity.lastTradePriceMinor << ','
            << commodity.cumulativeTradeQuantity << ';';
    }
    return out.str();
}

}  // namespace dcms::sim
