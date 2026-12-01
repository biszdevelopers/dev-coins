#include "simulations/reports/ReportWriter.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include "domain/common/Money.h"
#include "domain/common/Serialization.h"

namespace dcms::sim {
namespace {

const char* kDisclaimer =
    "Synthetic model output. It is not a price oracle, not investment "
    "advice, and not evidence of real market value. Results are conditional "
    "on the scenario assumptions.";

std::string fixedNumber(double value, int precision)
{
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::fixed << std::setprecision(precision) << value;
    return stream.str();
}

std::string minorAsDc(MinorUnits value)
{
    return dcms::formatDc(value);
}

std::string fractionalMinorAsDc(double value)
{
    return fixedNumber(value / 100.0, 2);
}

std::string percent(double fraction)
{
    return fixedNumber(fraction * 100.0, 2) + "%";
}

std::string yesNo(bool value)
{
    return value ? "yes" : "no";
}

std::string shockWindow(const EconomyConfig& config)
{
    if (config.shockStartDay < 0 || config.shockDurationDays <= 0)
        return "none";
    return "days " + std::to_string(config.shockStartDay) + "-" +
           std::to_string(config.shockStartDay +
                          config.shockDurationDays - 1);
}

std::string memberGrowthText(const EconomyConfig& config)
{
    if (config.memberGrowthEveryDays <= 0 ||
        config.memberGrowthCount <= 0)
        return "none";
    return "+" + std::to_string(config.memberGrowthCount) + " every " +
           std::to_string(config.memberGrowthEveryDays) + " days";
}

Json::Value jsonInt(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

Json::Value jsonUInt(std::uint64_t value)
{
    return Json::Value(static_cast<Json::UInt64>(value));
}

Json::Value jsonDouble(double value)
{
    if (!std::isfinite(value))
        return Json::Value(Json::nullValue);
    return Json::Value(value);
}

std::vector<std::string> assumptions()
{
    return {
        "Synthetic in-memory simulation only. No PostgreSQL, live balances, "
        "HTTP calls, or real market data are used.",
        "1 DC = 100 minor units. The USD reference conversion assumes "
        "1 DC = 1 USD at day 0; this is a modeling convention, not a claim "
        "about DC's real value.",
        "Limit orders are matched by price-time priority at the resting "
        "order price. Self-trades are skipped, unfilled orders are canceled "
        "at the end of each day, and short selling and leverage are not "
        "modeled.",
        "Daily rewards are granted to eligible participating agents under "
        "the selected policy. CONTRACTION tapers gross issuance; retirement "
        "burns a fraction of gross issuance before distribution.",
        "DCPI is the quantity-weighted median of (condition-adjusted USD "
        "reference per commodity unit / trade price in DC minor units), "
        "interpreted as USD per 1 DC. When there are no trades it is carried "
        "forward; days below the observation minimums are marked STALE.",
        "The Fisher index compares representative commodity prices and "
        "stock quantities with the day-0 basket; day 0 equals 1.0.",
        "VWAP and median price are pooled across commodity units, so they "
        "reflect the daily commodity mix. Per-commodity price levels are in "
        "the commodity table.",
        "Gini and HHI use agent wealth: unreserved balances plus holdings "
        "valued at the moving reference price. Velocity is daily DC trade "
        "notional divided by circulating DC, where circulating DC is the sum "
        "of participating agents' balances.",
        "Confidence labels are sample-size heuristics based on trade, "
        "category and trader counts, not statistical guarantees.",
        "Same seed and configuration reproduce the same synthetic path on "
        "the same build and platform. Last digits may differ across "
        "compilers or math libraries.",
        "Results are model-conditional and are not evidence of real market "
        "value, investment merit, or a price oracle.",
    };
}

Json::Value configJson(const EconomyConfig& config)
{
    Json::Value value(Json::objectValue);
    value["scenario"] = config.scenario;
    value["description"] = config.description;
    value["seed"] = jsonUInt(config.seed);
    value["days"] = jsonInt(config.days);
    value["initial_agents"] = jsonInt(config.initialAgents);
    value["policy"] = toString(config.policy);
    value["reward_distribution"] =
        toString(config.rewardDistribution);
    value["starting_balance_minor"] =
        jsonInt(config.startingBalanceMinor);
    value["daily_issuance_minor"] =
        jsonInt(config.dailyIssuanceMinor);
    value["issuance_per_member_minor"] =
        jsonInt(config.issuancePerMemberMinor);
    value["contraction_taper"] = jsonDouble(config.contractionTaper);
    value["retirement_rate"] = jsonDouble(config.retirementRate);
    value["participation_rate"] = jsonDouble(config.participationRate);
    value["order_aggressiveness"] =
        jsonDouble(config.orderAggressiveness);
    value["trade_frequency"] = jsonDouble(config.tradeFrequency);
    value["demand_multiplier"] = jsonDouble(config.demandMultiplier);
    value["supply_multiplier"] = jsonDouble(config.supplyMultiplier);
    value["demand_shock_multiplier"] =
        jsonDouble(config.demandShockMultiplier);
    value["supply_shock_multiplier"] =
        jsonDouble(config.supplyShockMultiplier);
    value["shock_start_day"] = jsonInt(config.shockStartDay);
    value["shock_duration_days"] = jsonInt(config.shockDurationDays);
    value["member_growth_every_days"] =
        jsonInt(config.memberGrowthEveryDays);
    value["member_growth_count"] = jsonInt(config.memberGrowthCount);
    value["inventory_growth_rate"] =
        jsonDouble(config.inventoryGrowthRate);
    value["wealth_concentration"] =
        jsonDouble(config.wealthConcentration);
    value["holdings_concentration"] =
        jsonDouble(config.holdingsConcentration);
    value["max_order_quantity"] = jsonInt(config.maxOrderQuantity);
    value["observation_minimums"] = Json::Value(Json::objectValue);
    value["observation_minimums"]["trades"] =
        jsonInt(config.observationMinTrades);
    value["observation_minimums"]["categories"] =
        jsonInt(config.observationMinCategories);
    value["observation_minimums"]["traders"] =
        jsonInt(config.observationMinTraders);
    value["confidence_thresholds"] = Json::Value(Json::objectValue);
    value["confidence_thresholds"]["high_trades"] =
        jsonInt(config.highMinTrades);
    value["confidence_thresholds"]["high_categories"] =
        jsonInt(config.highMinCategories);
    value["confidence_thresholds"]["high_traders"] =
        jsonInt(config.highMinTraders);
    value["confidence_thresholds"]["medium_trades"] =
        jsonInt(config.mediumMinTrades);
    value["confidence_thresholds"]["medium_categories"] =
        jsonInt(config.mediumMinCategories);
    value["confidence_thresholds"]["medium_traders"] =
        jsonInt(config.mediumMinTraders);
    return value;
}

Json::Value dailyJson(const DailyMetrics& day)
{
    Json::Value value(Json::objectValue);
    value["day"] = jsonInt(day.day);
    value["members"] = jsonInt(day.members);
    value["active_members"] = jsonInt(day.activeMembers);
    value["issuance_minor"] = jsonInt(day.issuanceMinor);
    value["retirements_minor"] = jsonInt(day.retirementsMinor);
    value["outstanding_supply_minor"] =
        jsonInt(day.outstandingSupplyMinor);
    value["circulating_supply_minor"] =
        jsonInt(day.circulatingSupplyMinor);
    value["trade_count"] = jsonInt(day.tradeCount);
    value["trade_quantity"] = jsonInt(day.tradeQuantity);
    value["trade_notional_minor"] =
        jsonInt(day.tradeNotionalMinor);
    value["vwap_minor"] = jsonDouble(day.vwapMinor);
    value["dcpi_usd_per_dc"] = jsonDouble(day.dcpiUsdPerDc);
    value["fisher_index"] = jsonDouble(day.fisherIndex);
    value["velocity"] = jsonDouble(day.velocity);
    value["gini"] = jsonDouble(day.gini);
    value["hhi"] = jsonDouble(day.hhi);
    value["trading_agents"] = jsonInt(day.tradingAgents);
    value["participation_rate"] = jsonDouble(day.participationRate);
    value["median_price_minor"] = jsonDouble(day.medianPriceMinor);
    value["categories_traded"] = jsonInt(day.categoriesTraded);
    value["dcpi_observations"] = jsonInt(day.dcpiObservations);
    value["stale"] = day.stale;
    value["confidence"] = toString(day.confidence);
    return value;
}

Json::Value aggregateJson(const AggregateMetrics& aggregate)
{
    Json::Value value(Json::objectValue);
    value["days"] = jsonInt(aggregate.days);
    value["total_issuance_minor"] =
        jsonInt(aggregate.totalIssuanceMinor);
    value["total_retirements_minor"] =
        jsonInt(aggregate.totalRetirementsMinor);
    value["final_outstanding_supply_minor"] =
        jsonInt(aggregate.finalOutstandingSupplyMinor);
    value["final_circulating_supply_minor"] =
        jsonInt(aggregate.finalCirculatingSupplyMinor);
    value["total_trades"] = jsonInt(aggregate.totalTrades);
    value["total_trade_quantity"] =
        jsonInt(aggregate.totalTradeQuantity);
    value["total_trade_notional_minor"] =
        jsonInt(aggregate.totalTradeNotionalMinor);
    value["aggregate_vwap_minor"] =
        jsonDouble(aggregate.aggregateVwapMinor);
    value["average_median_price_minor"] =
        jsonDouble(aggregate.averageMedianPriceMinor);
    value["average_velocity"] = jsonDouble(aggregate.averageVelocity);
    value["average_participation"] =
        jsonDouble(aggregate.averageParticipation);
    value["average_dcpi"] = jsonDouble(aggregate.averageDcpi);
    value["final_dcpi"] = jsonDouble(aggregate.finalDcpi);
    value["dcpi_change_pct"] = jsonDouble(aggregate.dcpiChangePct);
    value["final_fisher"] = jsonDouble(aggregate.finalFisher);
    value["final_gini"] = jsonDouble(aggregate.finalGini);
    value["final_hhi"] = jsonDouble(aggregate.finalHhi);
    value["stale_days"] = jsonInt(aggregate.staleDays);
    value["high_confidence_days"] =
        jsonInt(aggregate.highConfidenceDays);
    value["medium_confidence_days"] =
        jsonInt(aggregate.mediumConfidenceDays);
    value["low_confidence_days"] =
        jsonInt(aggregate.lowConfidenceDays);
    value["stale_confidence_days"] =
        jsonInt(aggregate.staleConfidenceDays);
    value["average_daily_trades"] =
        jsonDouble(aggregate.averageDailyTrades);
    value["final_confidence"] =
        toString(aggregate.finalConfidence);
    return value;
}

Json::Value commodityJson(const Commodity& commodity)
{
    Json::Value value(Json::objectValue);
    value["id"] = commodity.id;
    value["name"] = commodity.name;
    value["category"] = commodity.category;
    value["condition"] = toString(commodity.condition);
    value["reference_usd_cents"] =
        jsonInt(commodity.referenceUsdCents);
    value["effective_reference_usd_cents"] =
        jsonInt(effectiveReferenceUsdCents(commodity));
    value["stock"] = jsonInt(commodity.stock);
    value["day0_stock"] = jsonInt(commodity.day0Stock);
    value["day0_reference_price_minor"] =
        jsonInt(commodity.day0ReferencePriceMinor);
    value["final_reference_price_minor"] =
        jsonInt(commodity.referencePriceMinor);
    value["last_trade_price_minor"] =
        jsonInt(commodity.lastTradePriceMinor);
    value["cumulative_trade_quantity"] =
        jsonInt(commodity.cumulativeTradeQuantity);
    return value;
}

long double agentWealth(const Agent& agent,
                        const std::vector<Commodity>& commodities)
{
    long double wealth =
        static_cast<long double>(agent.balance) +
        static_cast<long double>(agent.reservedCash);
    for (std::size_t i = 0; i < commodities.size(); ++i)
    {
        wealth += static_cast<long double>(
                      agent.holdings[i] + agent.reservedUnits[i]) *
                  static_cast<long double>(
                      commodities[i].referencePriceMinor);
    }
    return wealth;
}

Json::Value agentJson(const Agent& agent,
                      const std::vector<Commodity>& commodities)
{
    Json::Value value(Json::objectValue);
    value["id"] = agent.id;
    value["initial_balance_minor"] = jsonInt(agent.initialBalance);
    value["balance_minor"] = jsonInt(agent.balance);
    value["reserved_cash_minor"] = jsonInt(agent.reservedCash);
    value["participating"] = agent.participating;
    value["savings_propensity"] = jsonDouble(agent.savingsPropensity);
    value["spending_propensity"] =
        jsonDouble(agent.spendingPropensity);
    value["earning_frequency"] = jsonDouble(agent.earningFrequency);
    value["trade_frequency"] = jsonDouble(agent.tradeFrequency);
    value["risk_tolerance"] = jsonDouble(agent.riskTolerance);
    value["cumulative_rewards_minor"] =
        jsonInt(agent.cumulativeRewards);
    value["wealth_minor"] = jsonInt(static_cast<std::int64_t>(
        std::llround(agentWealth(agent, commodities))));
    value["holdings"] = Json::Value(Json::arrayValue);
    value["reserved_units"] = Json::Value(Json::arrayValue);
    for (std::size_t i = 0; i < commodities.size(); ++i)
    {
        value["holdings"].append(jsonInt(agent.holdings[i]));
        value["reserved_units"].append(
            jsonInt(agent.reservedUnits[i]));
    }
    return value;
}

Json::Value summaryRow(const SimulationResult& result)
{
    Json::Value value(Json::objectValue);
    value["scenario"] = result.config.scenario;
    value["description"] = result.config.description;
    value["seed"] = jsonUInt(result.config.seed);
    value["days"] = jsonInt(result.aggregate.days);
    value["policy"] = toString(result.config.policy);
    value["reward_distribution"] =
        toString(result.config.rewardDistribution);
    value["final_members"] =
        jsonInt(static_cast<std::int64_t>(result.agents.size()));
    value["final_supply_minor"] =
        jsonInt(result.aggregate.finalOutstandingSupplyMinor);
    value["final_circulating_minor"] =
        jsonInt(result.aggregate.finalCirculatingSupplyMinor);
    value["total_issuance_minor"] =
        jsonInt(result.aggregate.totalIssuanceMinor);
    value["total_retirements_minor"] =
        jsonInt(result.aggregate.totalRetirementsMinor);
    value["final_dcpi"] = jsonDouble(result.aggregate.finalDcpi);
    value["dcpi_change_pct"] =
        jsonDouble(result.aggregate.dcpiChangePct);
    value["final_fisher"] = jsonDouble(result.aggregate.finalFisher);
    value["final_gini"] = jsonDouble(result.aggregate.finalGini);
    value["final_hhi"] = jsonDouble(result.aggregate.finalHhi);
    value["average_velocity"] =
        jsonDouble(result.aggregate.averageVelocity);
    value["total_trades"] = jsonInt(result.aggregate.totalTrades);
    value["stale_days"] = jsonInt(result.aggregate.staleDays);
    value["final_confidence"] =
        toString(result.aggregate.finalConfidence);
    value["report_base"] = ReportWriter::scenarioBaseName(result);
    return value;
}

bool ensureDirectory(const std::string& directory, std::string& error)
{
    if (directory.empty())
    {
        error = "output directory must not be empty";
        return false;
    }
    std::error_code code;
    std::filesystem::create_directories(directory, code);
    std::error_code checkCode;
    if (!std::filesystem::is_directory(directory, checkCode))
    {
        error = "cannot create output directory '" + directory + "'";
        if (code)
            error += ": " + code.message();
        else if (checkCode)
            error += ": " + checkCode.message();
        return false;
    }
    return true;
}

bool writeTextFile(const std::filesystem::path& path,
                   const std::string& text,
                   std::string& error)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file.is_open())
    {
        error = "cannot open report file '" + path.string() + "'";
        return false;
    }
    file << text;
    if (text.empty() || text.back() != '\n')
        file << '\n';
    if (!file.good())
    {
        error = "failed while writing report file '" + path.string() + "'";
        return false;
    }
    file.close();
    if (!file.good())
    {
        error = "failed to close report file '" + path.string() + "'";
        return false;
    }
    return true;
}

}  // namespace

std::string ReportWriter::scenarioBaseName(
    const SimulationResult& result)
{
    return result.config.scenario + "-seed-" +
           std::to_string(result.config.seed);
}

Json::Value ReportWriter::scenarioJson(
    const SimulationResult& result)
{
    Json::Value root(Json::objectValue);
    root["schema"] = "dcms-sim-v1";
    root["synthetic"] = true;
    root["disclaimer"] = kDisclaimer;
    root["scenario"] = result.config.scenario;
    root["description"] = result.config.description;
    root["seed"] = jsonUInt(result.config.seed);
    root["config"] = configJson(result.config);

    Json::Value assumptionArray(Json::arrayValue);
    for (const auto& text : assumptions())
        assumptionArray.append(text);
    root["assumptions"] = assumptionArray;

    Json::Value daily(Json::arrayValue);
    for (const auto& day : result.daily)
        daily.append(dailyJson(day));
    root["daily"] = daily;
    root["aggregate"] = aggregateJson(result.aggregate);

    Json::Value commodities(Json::arrayValue);
    for (const auto& commodity : result.commodities)
        commodities.append(commodityJson(commodity));
    root["commodities"] = commodities;

    Json::Value agents(Json::arrayValue);
    for (const auto& agent : result.agents)
        agents.append(agentJson(agent, result.commodities));
    root["agents"] = agents;
    return root;
}

Json::Value ReportWriter::summaryJson(
    const std::vector<SimulationResult>& results,
    std::uint64_t seed)
{
    Json::Value root(Json::objectValue);
    root["schema"] = "dcms-sim-summary-v1";
    root["synthetic"] = true;
    root["disclaimer"] = kDisclaimer;
    root["seed"] = jsonUInt(seed);
    Json::Value rows(Json::arrayValue);
    for (const auto& result : results)
        rows.append(summaryRow(result));
    root["scenarios"] = rows;
    return root;
}

std::string ReportWriter::scenarioMarkdown(
    const SimulationResult& result)
{
    std::ostringstream markdown;
    markdown.imbue(std::locale::classic());
    const EconomyConfig& config = result.config;

    markdown << "# DCMS Simulation: " << config.scenario << "\n\n";
    markdown << "Seed " << config.seed << ", " << config.days
             << " days. " << config.description << "\n\n";
    markdown << "> " << kDisclaimer << "\n\n";
    markdown << "All amounts are DC unless marked USD. 1 DC = 100 minor "
                "units. The JSON report is the machine-readable companion "
                "to this file.\n\n";

    markdown << "## Configuration\n\n";
    markdown << "| Setting | Value |\n|---|---|\n";
    markdown << "| Scenario | `" << config.scenario << "` |\n";
    markdown << "| Seed | " << config.seed << " |\n";
    markdown << "| Days | " << config.days << " |\n";
    markdown << "| Initial agents | " << config.initialAgents << " |\n";
    markdown << "| Final agents | " << result.agents.size() << " |\n";
    markdown << "| Issuance policy | " << toString(config.policy)
             << " |\n";
    markdown << "| Reward distribution | "
             << toString(config.rewardDistribution) << " |\n";
    markdown << "| Starting balance per agent | "
             << minorAsDc(config.startingBalanceMinor) << " DC |\n";
    markdown << "| Daily issuance base | "
             << minorAsDc(config.dailyIssuanceMinor) << " DC |\n";
    markdown << "| Issuance per member | "
             << minorAsDc(config.issuancePerMemberMinor) << " DC |\n";
    markdown << "| Contraction taper | "
             << fixedNumber(config.contractionTaper, 4) << " |\n";
    markdown << "| Retirement rate | "
             << percent(config.retirementRate) << " |\n";
    markdown << "| Participation rate | "
             << percent(config.participationRate) << " |\n";
    markdown << "| Order aggressiveness | "
             << fixedNumber(config.orderAggressiveness, 2) << " |\n";
    markdown << "| Trade frequency | "
             << fixedNumber(config.tradeFrequency, 2) << " |\n";
    markdown << "| Demand multiplier | "
             << fixedNumber(config.demandMultiplier, 2) << " |\n";
    markdown << "| Supply multiplier | "
             << fixedNumber(config.supplyMultiplier, 2) << " |\n";
    markdown << "| Shock window | " << shockWindow(config) << " |\n";
    markdown << "| Demand shock multiplier | "
             << fixedNumber(config.demandShockMultiplier, 2) << " |\n";
    markdown << "| Supply shock multiplier | "
             << fixedNumber(config.supplyShockMultiplier, 2) << " |\n";
    markdown << "| Member growth | " << memberGrowthText(config)
             << " |\n";
    markdown << "| Inventory growth | "
             << percent(config.inventoryGrowthRate) << " per day |\n";
    markdown << "| Wealth concentration | "
             << fixedNumber(config.wealthConcentration, 2) << " |\n";
    markdown << "| Holdings concentration | "
             << fixedNumber(config.holdingsConcentration, 2) << " |\n";
    markdown << "| Max order quantity | "
             << config.maxOrderQuantity << " units |\n";
    markdown << "| Observation minimums | "
             << config.observationMinTrades << " trades, "
             << config.observationMinCategories << " categories, "
             << config.observationMinTraders << " trading agents |\n\n";

    markdown << "## Assumptions\n\n";
    for (const auto& text : assumptions())
        markdown << "- " << text << "\n";
    markdown << "\n";

    markdown << "## Daily supply and activity\n\n";
    markdown << "| Day | Members | Active | Trading | Issuance DC | "
                "Retired DC | Outstanding DC | Circulating DC | Trades | "
                "Volume units | Notional DC | Velocity | Participation | "
                "Confidence | Stale |\n";
    markdown << "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|"
                "---:|---:|---|---|\n";
    for (const auto& day : result.daily)
    {
        markdown << "| " << day.day << " | " << day.members << " | "
                 << day.activeMembers << " | " << day.tradingAgents
                 << " | " << minorAsDc(day.issuanceMinor) << " | "
                 << minorAsDc(day.retirementsMinor) << " | "
                 << minorAsDc(day.outstandingSupplyMinor) << " | "
                 << minorAsDc(day.circulatingSupplyMinor) << " | "
                 << day.tradeCount << " | " << day.tradeQuantity
                 << " | " << minorAsDc(day.tradeNotionalMinor) << " | "
                 << fixedNumber(day.velocity, 4) << " | "
                 << percent(day.participationRate) << " | "
                 << toString(day.confidence) << " | "
                 << yesNo(day.stale) << " |\n";
    }
    markdown << "\n";

    markdown << "## Daily prices and concentration\n\n";
    markdown << "| Day | VWAP DC | Median DC | DCPI USD/DC | Fisher | "
                "Gini | HHI | Categories | DCPI obs | Confidence | Stale |\n";
    markdown << "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|\n";
    for (const auto& day : result.daily)
    {
        markdown << "| " << day.day << " | "
                 << fractionalMinorAsDc(day.vwapMinor) << " | "
                 << fractionalMinorAsDc(day.medianPriceMinor) << " | "
                 << fixedNumber(day.dcpiUsdPerDc, 4) << " | "
                 << fixedNumber(day.fisherIndex, 4) << " | "
                 << fixedNumber(day.gini, 4) << " | "
                 << fixedNumber(day.hhi, 1) << " | "
                 << day.categoriesTraded << " | "
                 << day.dcpiObservations << " | "
                 << toString(day.confidence) << " | "
                 << yesNo(day.stale) << " |\n";
    }
    markdown << "\n";

    markdown << "## Aggregate metrics\n\n";
    markdown << "| Metric | Value |\n|---|---|\n";
    markdown << "| Total issuance | "
             << minorAsDc(result.aggregate.totalIssuanceMinor)
             << " DC |\n";
    markdown << "| Total retirements | "
             << minorAsDc(result.aggregate.totalRetirementsMinor)
             << " DC |\n";
    markdown << "| Final outstanding supply | "
             << minorAsDc(
                    result.aggregate.finalOutstandingSupplyMinor)
             << " DC |\n";
    markdown << "| Final circulating supply | "
             << minorAsDc(
                    result.aggregate.finalCirculatingSupplyMinor)
             << " DC |\n";
    markdown << "| Total trades | " << result.aggregate.totalTrades
             << " |\n";
    markdown << "| Total trade quantity | "
             << result.aggregate.totalTradeQuantity << " units |\n";
    markdown << "| Total trade notional | "
             << minorAsDc(result.aggregate.totalTradeNotionalMinor)
             << " DC |\n";
    markdown << "| Aggregate VWAP (pooled) | "
             << fractionalMinorAsDc(
                    result.aggregate.aggregateVwapMinor)
             << " DC |\n";
    markdown << "| Average daily median price (pooled) | "
             << fractionalMinorAsDc(
                    result.aggregate.averageMedianPriceMinor)
             << " DC |\n";
    markdown << "| Average daily trades | "
             << fixedNumber(result.aggregate.averageDailyTrades, 2)
             << " |\n";
    markdown << "| Average velocity | "
             << fixedNumber(result.aggregate.averageVelocity, 4)
             << " |\n";
    markdown << "| Average participation | "
             << percent(result.aggregate.averageParticipation)
             << " |\n";
    markdown << "| Average DCPI | "
             << fixedNumber(result.aggregate.averageDcpi, 4)
             << " USD/DC |\n";
    markdown << "| Final DCPI | "
             << fixedNumber(result.aggregate.finalDcpi, 4)
             << " USD/DC |\n";
    markdown << "| DCPI change vs day 0 | "
             << fixedNumber(result.aggregate.dcpiChangePct, 2)
             << "% |\n";
    markdown << "| Final Fisher index | "
             << fixedNumber(result.aggregate.finalFisher, 4)
             << " |\n";
    markdown << "| Final Gini | "
             << fixedNumber(result.aggregate.finalGini, 4) << " |\n";
    markdown << "| Final HHI | "
             << fixedNumber(result.aggregate.finalHhi, 1) << " |\n";
    markdown << "| Stale days | " << result.aggregate.staleDays
             << " |\n";
    markdown << "| High confidence days | "
             << result.aggregate.highConfidenceDays << " |\n";
    markdown << "| Medium confidence days | "
             << result.aggregate.mediumConfidenceDays << " |\n";
    markdown << "| Low confidence days | "
             << result.aggregate.lowConfidenceDays << " |\n";
    markdown << "| Stale confidence days | "
             << result.aggregate.staleConfidenceDays << " |\n";
    markdown << "| Final confidence | "
             << toString(result.aggregate.finalConfidence) << " |\n\n";

    markdown << "## Commodities\n\n";
    markdown << "| ID | Name | Category | Condition | Reference USD | "
                "Effective USD | Stock | Day 0 stock | Day 0 price DC | "
                "Final reference DC | Last trade DC | Cumulative volume |\n";
    markdown << "|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const auto& commodity : result.commodities)
    {
        markdown << "| `" << commodity.id << "` | " << commodity.name
                 << " | " << commodity.category << " | "
                 << toString(commodity.condition) << " | "
                 << fixedNumber(
                        static_cast<double>(
                            commodity.referenceUsdCents) /
                            100.0,
                        2)
                 << " | "
                 << fixedNumber(
                        static_cast<double>(
                            effectiveReferenceUsdCents(commodity)) /
                            100.0,
                        2)
                 << " | " << commodity.stock << " | "
                 << commodity.day0Stock << " | "
                 << fractionalMinorAsDc(
                        static_cast<double>(
                            commodity.day0ReferencePriceMinor))
                 << " | "
                 << fractionalMinorAsDc(
                        static_cast<double>(
                            commodity.referencePriceMinor))
                 << " | "
                 << (commodity.lastTradePriceMinor > 0
                         ? fractionalMinorAsDc(
                               static_cast<double>(
                                   commodity.lastTradePriceMinor))
                         : std::string("-"))
                 << " | " << commodity.cumulativeTradeQuantity
                 << " |\n";
    }
    markdown << "\n";
    markdown << "Per-agent final balances and holdings are in the JSON "
                "report.\n\n";
    markdown << "---\n\n";
    markdown << kDisclaimer << "\n";
    return markdown.str();
}

std::string ReportWriter::summaryMarkdown(
    const std::vector<SimulationResult>& results,
    std::uint64_t seed)
{
    std::ostringstream markdown;
    markdown.imbue(std::locale::classic());
    markdown << "# DCMS Simulation Summary (seed " << seed << ")\n\n";
    markdown << "> " << kDisclaimer << "\n\n";
    markdown << "This table compares scenario parameter sets, including "
                "monetary policy variants. It is a synthetic comparison, "
                "not a policy recommendation.\n\n";
    markdown << "| Scenario | Policy | Rewards | Final members | Final "
                "supply DC | Issuance DC | Retired DC | Final DCPI | DCPI "
                "change | Fisher | Gini | HHI | Avg velocity | Trades | "
                "Stale days | Final confidence |\n";
    markdown << "|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|"
                "---:|---:|---:|---|\n";
    for (const auto& result : results)
    {
        markdown << "| `" << result.config.scenario << "` | "
                 << toString(result.config.policy) << " | "
                 << toString(result.config.rewardDistribution) << " | "
                 << result.agents.size() << " | "
                 << minorAsDc(
                        result.aggregate.finalOutstandingSupplyMinor)
                 << " | "
                 << minorAsDc(result.aggregate.totalIssuanceMinor)
                 << " | "
                 << minorAsDc(result.aggregate.totalRetirementsMinor)
                 << " | "
                 << fixedNumber(result.aggregate.finalDcpi, 4)
                 << " | "
                 << fixedNumber(result.aggregate.dcpiChangePct, 2)
                 << "% | "
                 << fixedNumber(result.aggregate.finalFisher, 4)
                 << " | "
                 << fixedNumber(result.aggregate.finalGini, 4)
                 << " | "
                 << fixedNumber(result.aggregate.finalHhi, 1)
                 << " | "
                 << fixedNumber(result.aggregate.averageVelocity, 4)
                 << " | " << result.aggregate.totalTrades << " | "
                 << result.aggregate.staleDays << " | "
                 << toString(result.aggregate.finalConfidence)
                 << " |\n";
    }
    markdown << "\n## Scenario notes\n\n";
    for (const auto& result : results)
        markdown << "- **`" << result.config.scenario << "`** - "
                 << result.config.description << "\n";
    markdown << "\n---\n\n";
    markdown << kDisclaimer << "\n";
    return markdown.str();
}

bool ReportWriter::writeScenario(const SimulationResult& result,
                                 const std::string& directory,
                                 std::string& error)
{
    if (!ensureDirectory(directory, error))
        return false;
    const std::string base = scenarioBaseName(result);
    const std::filesystem::path markdownPath =
        std::filesystem::path(directory) / (base + ".md");
    const std::filesystem::path jsonPath =
        std::filesystem::path(directory) / (base + ".json");
    if (!writeTextFile(markdownPath, scenarioMarkdown(result), error))
        return false;
    if (!writeTextFile(jsonPath,
                       dcms::canonicalJson(scenarioJson(result)),
                       error))
        return false;
    return true;
}

bool ReportWriter::writeSummary(
    const std::vector<SimulationResult>& results,
    std::uint64_t seed,
    const std::string& directory,
    std::string& error)
{
    if (!ensureDirectory(directory, error))
        return false;
    const std::string base = "summary-seed-" + std::to_string(seed);
    const std::filesystem::path markdownPath =
        std::filesystem::path(directory) / (base + ".md");
    const std::filesystem::path jsonPath =
        std::filesystem::path(directory) / (base + ".json");
    if (!writeTextFile(markdownPath,
                       summaryMarkdown(results, seed),
                       error))
        return false;
    if (!writeTextFile(jsonPath,
                       dcms::canonicalJson(summaryJson(results, seed)),
                       error))
        return false;
    return true;
}

}  // namespace dcms::sim
