#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "domain/common/Money.h"
#include "simulations/core/Random.h"

namespace dcms::sim {

using dcms::MinorUnits;

enum class MonetaryPolicy
{
    FixedEnvelope,
    Expansion,
    Contraction
};

enum class RewardDistribution
{
    Equal,
    Concentrated
};

enum class CommodityCondition
{
    Good,
    Fair,
    Worn
};

enum class OrderSide
{
    Buy,
    Sell
};

enum class Confidence
{
    High,
    Medium,
    Low,
    Stale
};

std::string toString(MonetaryPolicy policy);
std::string toString(RewardDistribution distribution);
std::string toString(CommodityCondition condition);
std::string toString(Confidence confidence);

double conditionFactor(CommodityCondition condition);

struct CommoditySeed
{
    std::string id;
    std::string name;
    std::string category;
    std::int64_t referenceUsdCents{0};
    std::int64_t stock{0};
    CommodityCondition condition{CommodityCondition::Good};
};

struct EconomyConfig
{
    std::string scenario;
    std::string description;
    std::uint64_t seed{2026};
    int days{180};
    int initialAgents{40};

    MonetaryPolicy policy{MonetaryPolicy::FixedEnvelope};
    RewardDistribution rewardDistribution{RewardDistribution::Equal};

    MinorUnits startingBalanceMinor{150000};
    MinorUnits dailyIssuanceMinor{5000};
    MinorUnits issuancePerMemberMinor{0};
    double contractionTaper{0.995};
    double retirementRate{0.0};

    double participationRate{1.0};
    double orderAggressiveness{0.5};
    double tradeFrequency{0.35};
    double demandMultiplier{1.0};
    double supplyMultiplier{1.0};

    double demandShockMultiplier{1.0};
    double supplyShockMultiplier{1.0};
    int shockStartDay{-1};
    int shockDurationDays{0};

    int memberGrowthEveryDays{0};
    int memberGrowthCount{0};
    double inventoryGrowthRate{0.0};

    double wealthConcentration{0.0};
    double holdingsConcentration{0.0};
    int maxOrderQuantity{4};

    int observationMinTrades{3};
    int observationMinCategories{2};
    int observationMinTraders{5};
    int highMinTrades{20};
    int highMinCategories{3};
    int highMinTraders{10};
    int mediumMinTrades{8};
    int mediumMinCategories{2};
    int mediumMinTraders{5};

    std::vector<CommoditySeed> commodities;
};

struct Agent
{
    std::string id;
    MinorUnits initialBalance{0};
    MinorUnits balance{0};
    MinorUnits reservedCash{0};
    double savingsPropensity{0.2};
    double spendingPropensity{0.8};
    double earningFrequency{0.6};
    double tradeFrequency{0.3};
    double riskTolerance{0.5};
    std::vector<std::int64_t> holdings;
    std::vector<std::int64_t> reservedUnits;
    bool participating{true};
    MinorUnits cumulativeRewards{0};
};

struct Commodity
{
    std::string id;
    std::string name;
    std::string category;
    std::int64_t referenceUsdCents{0};
    CommodityCondition condition{CommodityCondition::Good};
    std::int64_t stock{0};
    std::int64_t day0Stock{0};
    MinorUnits referencePriceMinor{0};
    MinorUnits day0ReferencePriceMinor{0};
    MinorUnits lastTradePriceMinor{0};
    std::int64_t cumulativeTradeQuantity{0};
    std::int64_t dayTradeQuantity{0};
    MinorUnits dayTradeNotional{0};
};

std::int64_t effectiveReferenceUsdCents(const Commodity& commodity);

struct Trade
{
    int day{0};
    int commodityIndex{0};
    std::string commodityId;
    std::string buyerId;
    std::string sellerId;
    MinorUnits priceMinor{0};
    std::int64_t quantity{0};
    MinorUnits notionalMinor{0};
    std::int64_t referenceUsdCents{0};
};

struct DailyMetrics
{
    int day{0};
    int members{0};
    int activeMembers{0};
    MinorUnits issuanceMinor{0};
    MinorUnits retirementsMinor{0};
    MinorUnits outstandingSupplyMinor{0};
    MinorUnits circulatingSupplyMinor{0};
    int tradeCount{0};
    std::int64_t tradeQuantity{0};
    MinorUnits tradeNotionalMinor{0};
    double vwapMinor{0.0};
    double dcpiUsdPerDc{0.0};
    double fisherIndex{0.0};
    double velocity{0.0};
    double gini{0.0};
    double hhi{0.0};
    int tradingAgents{0};
    double participationRate{0.0};
    double medianPriceMinor{0.0};
    int categoriesTraded{0};
    int dcpiObservations{0};
    bool stale{false};
    Confidence confidence{Confidence::Stale};
};

struct AggregateMetrics
{
    int days{0};
    MinorUnits totalIssuanceMinor{0};
    MinorUnits totalRetirementsMinor{0};
    MinorUnits finalOutstandingSupplyMinor{0};
    MinorUnits finalCirculatingSupplyMinor{0};
    int totalTrades{0};
    std::int64_t totalTradeQuantity{0};
    MinorUnits totalTradeNotionalMinor{0};
    double aggregateVwapMinor{0.0};
    double averageMedianPriceMinor{0.0};
    double averageVelocity{0.0};
    double averageParticipation{0.0};
    double averageDcpi{0.0};
    double finalDcpi{0.0};
    double dcpiChangePct{0.0};
    double finalFisher{0.0};
    double finalGini{0.0};
    double finalHhi{0.0};
    int staleDays{0};
    int highConfidenceDays{0};
    int mediumConfidenceDays{0};
    int lowConfidenceDays{0};
    int staleConfidenceDays{0};
    double averageDailyTrades{0.0};
    Confidence finalConfidence{Confidence::Stale};
};

struct SimulationResult
{
    EconomyConfig config;
    std::vector<Agent> agents;
    std::vector<Commodity> commodities;
    std::vector<Trade> trades;
    std::vector<DailyMetrics> daily;
    AggregateMetrics aggregate;
};

// Stable fingerprint over daily metrics, trades and final state. Used by
// --self-test to prove that a repeated run with the same seed is identical.
std::string deterministicSignature(const SimulationResult& result);

class Economy
{
public:
    explicit Economy(EconomyConfig config);

    SimulationResult run();

    static bool validateConfig(const EconomyConfig& config,
                               std::string& error);

private:
    struct BookOrder
    {
        std::string id;
        int agentIndex{0};
        OrderSide side{OrderSide::Buy};
        int commodityIndex{0};
        MinorUnits price{0};
        std::int64_t remaining{0};
        std::uint64_t sequence{0};
    };

    void initialize();
    void createAgents(int count, bool grantStartingBalance);
    void allocateInitialHoldings(int commodityIndex, std::int64_t stock);
    void applyMemberGrowth(int day);
    void applyInventoryGrowth(int day);
    void updateReferencePrices(int day);
    void blendReferencePricesFromTrades();
    void resetDayStats();
    void issueRewards(int day);
    std::int64_t grossIssuanceForDay(int day, int members) const;
    bool isShockDay(int day) const;
    double effectiveDemand(int day) const;
    double effectiveSupply(int day) const;

    void generateOrders(int day,
                        std::vector<std::vector<BookOrder>>& books);
    void matchCommodityOrders(int day,
                              int commodityIndex,
                              std::vector<BookOrder>& incomingOrders);
    void settleFill(int day,
                    BookOrder& incoming,
                    BookOrder& resting,
                    MinorUnits price,
                    std::int64_t quantity);
    void cancelBook(int commodityIndex, std::vector<BookOrder>& book);
    void validateDailyInvariants(int day);

    DailyMetrics computeDailyMetrics(int day, std::size_t tradeStart);
    AggregateMetrics computeAggregateMetrics() const;
    long double agentWealthMinor(const Agent& agent) const;
    std::string orderId(int day, std::uint64_t sequence) const;

    EconomyConfig config_;
    DeterministicRandom rng_;
    std::vector<Agent> agents_;
    std::vector<Commodity> commodities_;
    std::vector<Trade> trades_;
    std::vector<DailyMetrics> daily_;

    MinorUnits totalSupplyMinor_{0};
    MinorUnits dayIssuanceMinor_{0};
    MinorUnits dayRetirementsMinor_{0};
    double lastDcpi_{1.0};
    std::vector<double> basePrices_;
    std::vector<double> baseQuantities_;
    bool baseCaptured_{false};
    std::uint64_t orderSequence_{0};
    int nextAgentNumber_{0};
};

}  // namespace dcms::sim
