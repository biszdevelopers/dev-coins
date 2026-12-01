#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "simulations/model/Economy.h"
#include "simulations/reports/ReportWriter.h"
#include "simulations/scenarios/Scenarios.h"

namespace {

using dcms::MinorUnits;
using dcms::sim::AggregateMetrics;
using dcms::sim::Agent;
using dcms::sim::Commodity;
using dcms::sim::Confidence;
using dcms::sim::DailyMetrics;
using dcms::sim::Economy;
using dcms::sim::EconomyConfig;
using dcms::sim::ReportWriter;
using dcms::sim::ScenarioDefinition;
using dcms::sim::SimulationResult;
using dcms::sim::Trade;

struct Options
{
    std::string scenario{"all"};
    std::uint64_t seed{2026};
    int days{180};
    int agents{40};
    bool noWrite{false};
    std::string outDir{"simulations/reports"};
    bool selfTest{false};
    bool help{false};
};

void printUsage(std::ostream& out)
{
    out << "Usage: dcms-sim [--scenario NAME|all] [--seed N] [--days N] "
           "[--agents N] [--no-write] [--out DIR] [--self-test]\n"
           "\n"
           "Defaults: scenario all, seed 2026, days 180, agents 40, "
           "out simulations/reports.\n"
           "\n"
           "Scenarios: ";
    const auto names = dcms::sim::scenarioNames();
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (i != 0)
            out << ", ";
        out << names[i];
    }
    out << "\n";
}

std::string fixedNumber(double value, int precision)
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::fixed << std::setprecision(precision) << value;
    return stream.str();
}

bool parseU64(const std::string& text, std::uint64_t& out)
{
    if (text.empty())
        return false;
    for (const char character : text)
    {
        if (character < '0' || character > '9')
            return false;
    }
    errno = 0;
    char* end = nullptr;
    const unsigned long long value =
        std::strtoull(text.c_str(), &end, 10);
    if (errno == ERANGE || end == text.c_str() || *end != '\0')
        return false;
    out = static_cast<std::uint64_t>(value);
    return true;
}

bool parsePositiveInt(const std::string& text, int& out)
{
    std::uint64_t value = 0;
    if (!parseU64(text, value) || value == 0 ||
        value > static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
        return false;
    out = static_cast<int>(value);
    return true;
}

bool parseArgs(int argc, char** argv, Options& options, std::string& error)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string argument = argv[i];
        std::string key = argument;
        std::string value;
        const std::size_t equals = argument.find('=');
        const bool inlineValue = equals != std::string::npos;
        if (inlineValue)
        {
            key = argument.substr(0, equals);
            value = argument.substr(equals + 1);
        }

        const auto takeValue = [&](std::string& target) -> bool {
            if (inlineValue)
            {
                target = value;
                return !target.empty();
            }
            if (i + 1 >= argc)
                return false;
            target = argv[++i];
            return !target.empty();
        };

        if (key == "--help" || key == "-h")
        {
            options.help = true;
        }
        else if (key == "--scenario")
        {
            std::string scenario;
            if (!takeValue(scenario) || scenario.empty())
            {
                error = "missing or empty value for --scenario";
                return false;
            }
            options.scenario = scenario;
        }
        else if (key == "--seed")
        {
            std::string text;
            if (!takeValue(text))
            {
                error = "missing value for --seed";
                return false;
            }
            if (!parseU64(text, options.seed))
            {
                error = "invalid seed '" + text +
                        "'; expected an unsigned integer";
                return false;
            }
        }
        else if (key == "--days")
        {
            std::string text;
            if (!takeValue(text))
            {
                error = "missing value for --days";
                return false;
            }
            if (!parsePositiveInt(text, options.days) ||
                options.days > 10000)
            {
                error = "invalid days '" + text +
                        "'; expected 1..10000";
                return false;
            }
        }
        else if (key == "--agents")
        {
            std::string text;
            if (!takeValue(text))
            {
                error = "missing value for --agents";
                return false;
            }
            if (!parsePositiveInt(text, options.agents) ||
                options.agents > 10000)
            {
                error = "invalid agents '" + text +
                        "'; expected 1..10000";
                return false;
            }
        }
        else if (key == "--out")
        {
            std::string directory;
            if (!takeValue(directory) || directory.empty())
            {
                error = "missing or empty value for --out";
                return false;
            }
            options.outDir = directory;
        }
        else if (key == "--no-write")
        {
            if (!value.empty())
            {
                error = "--no-write does not take a value";
                return false;
            }
            options.noWrite = true;
        }
        else if (key == "--self-test")
        {
            if (!value.empty())
            {
                error = "--self-test does not take a value";
                return false;
            }
            options.selfTest = true;
        }
        else if (!argument.empty() && argument[0] == '-')
        {
            error = "unknown option '" + argument + "'";
            return false;
        }
        else
        {
            error = "unexpected argument '" + argument + "'";
            return false;
        }
    }
    return true;
}

void applyOptions(EconomyConfig& config, const Options& options)
{
    config.seed = options.seed;
    config.days = options.days;
    config.initialAgents = options.agents;
}

void printScenarioSummary(const SimulationResult& result)
{
    const AggregateMetrics& aggregate = result.aggregate;
    std::cout << "scenario=" << result.config.scenario
              << " seed=" << result.config.seed
              << " days=" << result.config.days
              << " members=" << result.agents.size()
              << " policy=" << dcms::sim::toString(result.config.policy)
              << " trades=" << aggregate.totalTrades
              << " final_supply_dc="
              << dcms::formatDc(aggregate.finalOutstandingSupplyMinor)
              << " total_issuance_dc="
              << dcms::formatDc(aggregate.totalIssuanceMinor)
              << " final_dcpi=" << fixedNumber(aggregate.finalDcpi, 4)
              << " dcpi_change_pct="
              << fixedNumber(aggregate.dcpiChangePct, 2)
              << " fisher=" << fixedNumber(aggregate.finalFisher, 4)
              << " gini=" << fixedNumber(aggregate.finalGini, 4)
              << " hhi=" << fixedNumber(aggregate.finalHhi, 1)
              << " stale_days=" << aggregate.staleDays
              << " final_confidence="
              << dcms::sim::toString(aggregate.finalConfidence)
              << "\n";
}

void printComparison(const std::vector<SimulationResult>& results)
{
    std::cout << "\nSummary (synthetic, model-conditional):\n";
    for (const auto& result : results)
    {
        std::cout << "  " << std::left << std::setw(22)
                  << result.config.scenario << " supply="
                  << std::right << std::setw(12)
                  << dcms::formatDc(
                         result.aggregate.finalOutstandingSupplyMinor)
                  << " DC  dcpi=" << std::setw(10)
                  << fixedNumber(result.aggregate.finalDcpi, 4)
                  << "  fisher=" << std::setw(8)
                  << fixedNumber(result.aggregate.finalFisher, 4)
                  << "  gini=" << std::setw(7)
                  << fixedNumber(result.aggregate.finalGini, 4)
                  << "  stale=" << std::setw(4)
                  << result.aggregate.staleDays << "\n";
    }
}

bool writeScenarioReport(const SimulationResult& result,
                         const std::string& directory,
                         std::string& error)
{
    if (!ReportWriter::writeScenario(result, directory, error))
        return false;
    const std::filesystem::path markdown =
        std::filesystem::path(directory) /
        (ReportWriter::scenarioBaseName(result) + ".md");
    const std::filesystem::path json =
        std::filesystem::path(directory) /
        (ReportWriter::scenarioBaseName(result) + ".json");
    std::cout << "wrote " << markdown.string() << "\n";
    std::cout << "wrote " << json.string() << "\n";
    return true;
}

int runSimulations(const std::vector<ScenarioDefinition>& scenarios,
                   const Options& options)
{
    std::vector<SimulationResult> results;
    results.reserve(scenarios.size());
    for (const auto& scenario : scenarios)
    {
        EconomyConfig config = scenario.config;
        applyOptions(config, options);

        std::string error;
        if (!Economy::validateConfig(config, error))
        {
            std::cerr << "dcms-sim: invalid configuration for "
                      << scenario.name << ": " << error << "\n";
            return 1;
        }

        Economy economy(config);
        SimulationResult result = economy.run();
        printScenarioSummary(result);

        if (!options.noWrite &&
            !writeScenarioReport(result, options.outDir, error))
        {
            std::cerr << "dcms-sim: " << error << "\n";
            return 1;
        }
        results.push_back(std::move(result));
    }

    if (results.size() > 1)
    {
        if (options.noWrite)
        {
            printComparison(results);
        }
        else
        {
            std::string error;
            if (!ReportWriter::writeSummary(
                    results, options.seed, options.outDir, error))
            {
                std::cerr << "dcms-sim: " << error << "\n";
                return 1;
            }
            const std::filesystem::path markdown =
                std::filesystem::path(options.outDir) /
                ("summary-seed-" + std::to_string(options.seed) + ".md");
            const std::filesystem::path json =
                std::filesystem::path(options.outDir) /
                ("summary-seed-" + std::to_string(options.seed) + ".json");
            std::cout << "wrote " << markdown.string() << "\n";
            std::cout << "wrote " << json.string() << "\n";
        }
    }
    return 0;
}

void check(bool condition,
           const std::string& label,
           std::vector<std::string>& failures)
{
    if (!condition)
        failures.push_back(label);
}

bool finitePositive(double value)
{
    return std::isfinite(value) && value > 0.0;
}

bool finiteNonNegative(double value)
{
    return std::isfinite(value) && value >= 0.0;
}

void validateResult(const SimulationResult& result,
                    std::vector<std::string>& failures)
{
    const EconomyConfig& config = result.config;
    const AggregateMetrics& aggregate = result.aggregate;

    check(result.daily.size() ==
              static_cast<std::size_t>(config.days),
          "daily series length does not match configured days",
          failures);
    check(aggregate.days == config.days,
          "aggregate day count does not match configured days",
          failures);
    check(result.agents.size() >=
              static_cast<std::size_t>(config.initialAgents),
          "final member count is below initial agents",
          failures);

    std::map<std::string, std::size_t> agentIndex;
    MinorUnits initialSupply = 0;
    MinorUnits rewardSum = 0;
    for (std::size_t i = 0; i < result.agents.size(); ++i)
    {
        const Agent& agent = result.agents[i];
        check(agentIndex.emplace(agent.id, i).second,
              "duplicate agent id " + agent.id,
              failures);
        check(agent.initialBalance >= 0,
              "negative initial balance for " + agent.id,
              failures);
        check(agent.balance >= 0,
              "negative final balance for " + agent.id,
              failures);
        check(agent.reservedCash == 0,
              "reserved cash remains for " + agent.id,
              failures);
        check(agent.cumulativeRewards >= 0,
              "negative cumulative rewards for " + agent.id,
              failures);
        for (const auto quantity : agent.holdings)
            check(quantity >= 0,
                  "negative holding for " + agent.id,
                  failures);
        for (const auto quantity : agent.reservedUnits)
            check(quantity == 0,
                  "reserved units remain for " + agent.id,
                  failures);
        initialSupply += agent.initialBalance;
        rewardSum += agent.cumulativeRewards;
    }
    check(initialSupply ==
              config.startingBalanceMinor * config.initialAgents,
          "initial balances do not equal configured initial supply",
          failures);

    MinorUnits sumDailyIssuance = 0;
    MinorUnits sumDailyRetirements = 0;
    int sumDailyTrades = 0;
    std::int64_t sumDailyQuantity = 0;
    MinorUnits sumDailyNotional = 0;
    int staleDays = 0;
    int highDays = 0;
    int mediumDays = 0;
    int lowDays = 0;
    int staleConfidenceDays = 0;
    for (const auto& day : result.daily)
    {
        check(day.members >= 1, "daily member count is zero", failures);
        check(day.activeMembers >= 0 &&
                  day.activeMembers <= day.members,
              "invalid active member count",
              failures);
        check(day.tradingAgents >= 0 &&
                  day.tradingAgents <= day.members,
              "invalid trading agent count",
              failures);
        check(day.issuanceMinor >= 0,
              "negative daily issuance",
              failures);
        check(day.retirementsMinor >= 0,
              "negative daily retirement",
              failures);
        check(day.outstandingSupplyMinor >= 0,
              "negative outstanding supply",
              failures);
        check(day.circulatingSupplyMinor >= 0 &&
                  day.circulatingSupplyMinor <=
                      day.outstandingSupplyMinor,
              "invalid circulating supply",
              failures);
        check(day.tradeCount >= 0 && day.tradeQuantity >= 0 &&
                  day.tradeNotionalMinor >= 0,
              "negative daily trade total",
              failures);
        check(finiteNonNegative(day.vwapMinor),
              "non-finite daily VWAP",
              failures);
        check(finitePositive(day.dcpiUsdPerDc),
              "non-positive daily DCPI",
              failures);
        check(finitePositive(day.fisherIndex),
              "non-positive daily Fisher index",
              failures);
        check(finiteNonNegative(day.velocity),
              "non-finite daily velocity",
              failures);
        check(std::isfinite(day.gini) && day.gini >= 0.0 &&
                  day.gini <= 1.0,
              "daily Gini outside [0, 1]",
              failures);
        check(std::isfinite(day.hhi) && day.hhi >= 0.0 &&
                  day.hhi <= 10000.0,
              "daily HHI outside [0, 10000]",
              failures);
        check(std::isfinite(day.participationRate) &&
                  day.participationRate >= 0.0 &&
                  day.participationRate <= 1.0,
              "daily participation outside [0, 1]",
              failures);
        check(finiteNonNegative(day.medianPriceMinor),
              "non-finite daily median price",
              failures);
        check(day.categoriesTraded >= 0 &&
                  day.categoriesTraded <=
                      static_cast<int>(result.commodities.size()),
              "invalid category count",
              failures);
        if (day.tradeCount > 0)
        {
            check(day.vwapMinor > 0.0,
                  "zero VWAP with trades",
                  failures);
            check(day.medianPriceMinor > 0.0,
                  "zero median price with trades",
                  failures);
            check(day.dcpiObservations > 0,
                  "no DCPI observations with trades",
                  failures);
        }
        else
        {
            check(day.stale,
                  "zero-trade day is not marked stale",
                  failures);
        }
        if (day.confidence != Confidence::Stale)
        {
            check(day.tradeCount >= config.observationMinTrades &&
                      day.categoriesTraded >=
                          config.observationMinCategories &&
                      day.tradingAgents >=
                          config.observationMinTraders,
                  "confidence label exceeds observation minimums",
                  failures);
        }
        if (day.stale)
            ++staleDays;
        switch (day.confidence)
        {
            case Confidence::High:
                ++highDays;
                break;
            case Confidence::Medium:
                ++mediumDays;
                break;
            case Confidence::Low:
                ++lowDays;
                break;
            case Confidence::Stale:
                ++staleConfidenceDays;
                break;
        }

        sumDailyIssuance += day.issuanceMinor;
        sumDailyRetirements += day.retirementsMinor;
        sumDailyTrades += day.tradeCount;
        sumDailyQuantity += day.tradeQuantity;
        sumDailyNotional += day.tradeNotionalMinor;
    }

    check(!result.daily.empty(), "daily series is empty", failures);
    if (!result.daily.empty())
    {
        check(std::fabs(result.daily.front().fisherIndex - 1.0) <
                  1e-12,
              "day-0 Fisher index is not 1.0",
              failures);
        check(aggregate.finalOutstandingSupplyMinor ==
                  result.daily.back().outstandingSupplyMinor,
              "aggregate final supply does not match last day",
              failures);
        check(aggregate.finalCirculatingSupplyMinor ==
                  result.daily.back().circulatingSupplyMinor,
              "aggregate circulating supply does not match last day",
              failures);
        check(aggregate.finalDcpi ==
                  result.daily.back().dcpiUsdPerDc,
              "aggregate final DCPI does not match last day",
              failures);
        check(aggregate.finalFisher ==
                  result.daily.back().fisherIndex,
              "aggregate final Fisher does not match last day",
              failures);
        check(aggregate.finalGini == result.daily.back().gini,
              "aggregate final Gini does not match last day",
              failures);
        check(aggregate.finalHhi == result.daily.back().hhi,
              "aggregate final HHI does not match last day",
              failures);
        check(aggregate.finalConfidence ==
                  result.daily.back().confidence,
              "aggregate final confidence does not match last day",
              failures);
    }

    check(aggregate.totalIssuanceMinor == sumDailyIssuance,
          "aggregate issuance does not match daily sum",
          failures);
    check(aggregate.totalRetirementsMinor ==
              sumDailyRetirements,
          "aggregate retirements do not match daily sum",
          failures);
    check(aggregate.totalTrades == sumDailyTrades,
          "aggregate trades do not match daily sum",
          failures);
    check(aggregate.totalTradeQuantity == sumDailyQuantity,
          "aggregate quantity does not match daily sum",
          failures);
    check(aggregate.totalTradeNotionalMinor ==
              sumDailyNotional,
          "aggregate notional does not match daily sum",
          failures);
    check(aggregate.totalTrades ==
              static_cast<int>(result.trades.size()),
          "aggregate trades do not match trade list",
          failures);
    check(aggregate.staleDays == staleDays,
          "aggregate stale days do not match daily sum",
          failures);
    check(aggregate.highConfidenceDays == highDays,
          "aggregate high-confidence days do not match daily sum",
          failures);
    check(aggregate.mediumConfidenceDays == mediumDays,
          "aggregate medium-confidence days do not match daily sum",
          failures);
    check(aggregate.lowConfidenceDays == lowDays,
          "aggregate low-confidence days do not match daily sum",
          failures);
    check(aggregate.staleConfidenceDays ==
              staleConfidenceDays,
          "aggregate stale-confidence days do not match daily sum",
          failures);
    check(aggregate.highConfidenceDays +
                  aggregate.mediumConfidenceDays +
                  aggregate.lowConfidenceDays +
                  aggregate.staleConfidenceDays ==
              config.days,
          "confidence day counts do not add to total days",
          failures);
    check(finiteNonNegative(aggregate.aggregateVwapMinor),
          "non-finite aggregate VWAP",
          failures);
    check(finiteNonNegative(aggregate.averageMedianPriceMinor),
          "non-finite average median price",
          failures);
    if (aggregate.totalTrades > 0)
        check(aggregate.aggregateVwapMinor > 0.0,
              "zero aggregate VWAP with trades",
              failures);
    check(finiteNonNegative(aggregate.averageVelocity),
          "non-finite average velocity",
          failures);
    check(std::isfinite(aggregate.averageParticipation) &&
              aggregate.averageParticipation >= 0.0 &&
              aggregate.averageParticipation <= 1.0,
          "average participation outside [0, 1]",
          failures);
    check(finitePositive(aggregate.averageDcpi),
          "non-positive average DCPI",
          failures);
    check(finitePositive(aggregate.finalDcpi),
          "non-positive final DCPI",
          failures);
    check(std::isfinite(aggregate.dcpiChangePct),
          "non-finite DCPI change",
          failures);
    check(finiteNonNegative(aggregate.averageDailyTrades),
          "non-finite average daily trades",
          failures);

    const MinorUnits expectedFinalSupply =
        initialSupply + aggregate.totalIssuanceMinor -
        aggregate.totalRetirementsMinor;
    check(expectedFinalSupply ==
              aggregate.finalOutstandingSupplyMinor,
          "ledger does not balance to initial plus net issuance",
          failures);
    check(rewardSum ==
              aggregate.totalIssuanceMinor -
                  aggregate.totalRetirementsMinor,
          "distributed rewards do not equal net issuance",
          failures);

    MinorUnits balanceSum = 0;
    for (const auto& agent : result.agents)
        balanceSum += agent.balance;
    check(balanceSum == aggregate.finalOutstandingSupplyMinor,
          "final balance sum does not match outstanding supply",
          failures);

    std::vector<MinorUnits> reconstructed;
    reconstructed.reserve(result.agents.size());
    for (const auto& agent : result.agents)
        reconstructed.push_back(agent.initialBalance +
                                agent.cumulativeRewards);
    for (const auto& trade : result.trades)
    {
        check(trade.priceMinor > 0, "non-positive trade price",
              failures);
        check(trade.quantity > 0, "non-positive trade quantity",
              failures);
        check(trade.day >= 0 && trade.day < config.days,
              "trade day outside simulation", failures);
        check(trade.commodityIndex >= 0 &&
                  trade.commodityIndex <
                      static_cast<int>(result.commodities.size()),
              "trade commodity index invalid", failures);
        if (trade.commodityIndex >= 0 &&
            trade.commodityIndex <
                static_cast<int>(result.commodities.size()))
        {
            check(trade.commodityId ==
                      result.commodities[static_cast<std::size_t>(
                                             trade.commodityIndex)]
                          .id,
                  "trade commodity id mismatch", failures);
        }
        check(trade.buyerId != trade.sellerId,
              "self trade in trade list", failures);
        check(trade.referenceUsdCents > 0,
              "non-positive trade reference value", failures);
        bool notionalValid = false;
        if (trade.priceMinor > 0 && trade.quantity > 0 &&
            trade.priceMinor <=
                std::numeric_limits<MinorUnits>::max() /
                    trade.quantity)
            notionalValid =
                trade.notionalMinor ==
                trade.priceMinor * trade.quantity;
        check(notionalValid,
              "trade notional is not price times quantity", failures);
        const auto buyer = agentIndex.find(trade.buyerId);
        const auto seller = agentIndex.find(trade.sellerId);
        check(buyer != agentIndex.end(),
              "unknown trade buyer " + trade.buyerId, failures);
        check(seller != agentIndex.end(),
              "unknown trade seller " + trade.sellerId, failures);
        if (buyer != agentIndex.end() && seller != agentIndex.end())
        {
            reconstructed[buyer->second] -= trade.notionalMinor;
            reconstructed[seller->second] += trade.notionalMinor;
        }
    }
    if (reconstructed.size() == result.agents.size())
    {
        for (std::size_t i = 0; i < result.agents.size(); ++i)
            check(reconstructed[i] == result.agents[i].balance,
                  "cash flow reconstruction mismatch for " +
                      result.agents[i].id,
                  failures);
    }

    for (std::size_t commodityIndex = 0;
         commodityIndex < result.commodities.size();
         ++commodityIndex)
    {
        const Commodity& commodity =
            result.commodities[commodityIndex];
        check(commodity.stock > 0,
              "commodity stock is not positive", failures);
        check(commodity.day0Stock > 0,
              "commodity day-0 stock is not positive", failures);
        check(commodity.stock >= commodity.day0Stock,
              "commodity stock contracted below day 0", failures);
        check(commodity.referencePriceMinor > 0,
              "commodity reference price is not positive", failures);
        check(commodity.day0ReferencePriceMinor > 0,
              "commodity day-0 reference price is not positive",
              failures);
        check(commodity.cumulativeTradeQuantity >= 0,
              "negative cumulative commodity volume", failures);
        if (commodity.cumulativeTradeQuantity > 0)
            check(commodity.lastTradePriceMinor > 0,
                  "missing last trade price with cumulative volume",
                  failures);

        std::int64_t holdingSum = 0;
        for (const auto& agent : result.agents)
            holdingSum += agent.holdings[commodityIndex];
        check(holdingSum == commodity.stock,
              "commodity holdings do not match stock", failures);

        std::int64_t tradeQuantity = 0;
        for (const auto& trade : result.trades)
        {
            if (trade.commodityIndex ==
                static_cast<int>(commodityIndex))
                tradeQuantity += trade.quantity;
        }
        check(tradeQuantity ==
                  commodity.cumulativeTradeQuantity,
              "commodity cumulative volume mismatch", failures);
    }
}

int runSelfTest(const std::vector<ScenarioDefinition>& scenarios,
                const Options& options)
{
    int failedScenarios = 0;
    for (const auto& scenario : scenarios)
    {
        EconomyConfig config = scenario.config;
        applyOptions(config, options);
        std::string configError;
        if (!Economy::validateConfig(config, configError))
        {
            std::cerr << "self-test " << scenario.name
                      << ": FAIL (configuration: " << configError
                      << ")\n";
            ++failedScenarios;
            continue;
        }

        try
        {
            Economy first(config);
            SimulationResult firstResult = first.run();
            Economy second(config);
            SimulationResult secondResult = second.run();

            std::vector<std::string> failures;
            validateResult(firstResult, failures);
            const std::string firstSignature =
                dcms::sim::deterministicSignature(firstResult);
            const std::string secondSignature =
                dcms::sim::deterministicSignature(secondResult);
            if (firstSignature != secondSignature)
                failures.push_back(
                    "same-seed runs produced different signatures");

            if (failures.empty())
            {
                std::cout << "self-test " << scenario.name
                          << ": PASS (days=" << config.days
                          << ", trades="
                          << firstResult.aggregate.totalTrades
                          << ", signature_bytes="
                          << firstSignature.size() << ")\n";
            }
            else
            {
                std::cout << "self-test " << scenario.name
                          << ": FAIL\n";
                for (const auto& failure : failures)
                    std::cerr << "  - " << failure << "\n";
                ++failedScenarios;
            }
        }
        catch (const std::exception& exception)
        {
            std::cerr << "self-test " << scenario.name
                      << ": FAIL (exception: " << exception.what()
                      << ")\n";
            ++failedScenarios;
        }
    }

    if (failedScenarios != 0)
    {
        std::cerr << "self-test: " << failedScenarios
                  << " scenario(s) failed\n";
        return 1;
    }
    std::cout << "self-test: all " << scenarios.size()
              << " scenario(s) passed\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv)
{
    Options options;
    std::string error;
    if (!parseArgs(argc, argv, options, error))
    {
        std::cerr << "dcms-sim: " << error << "\n";
        printUsage(std::cerr);
        return 2;
    }
    if (options.help)
    {
        printUsage(std::cout);
        return 0;
    }

    try
    {
        std::vector<ScenarioDefinition> selected;
        if (options.scenario == "all")
        {
            selected = dcms::sim::buildScenarios();
        }
        else
        {
            ScenarioDefinition scenario;
            if (!dcms::sim::findScenario(options.scenario, scenario))
            {
                std::cerr << "dcms-sim: unknown scenario '"
                          << options.scenario << "'\n";
                printUsage(std::cerr);
                return 2;
            }
            selected.push_back(std::move(scenario));
        }

        if (options.selfTest)
            return runSelfTest(selected, options);
        return runSimulations(selected, options);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "dcms-sim: error: " << exception.what() << "\n";
        return 1;
    }
}
