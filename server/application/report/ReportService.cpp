#include "application/report/ReportService.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <drogon/orm/DbClient.h>

#include "domain/common/Serialization.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/ReportServiceRepository.h"
#include "infrastructure/database/queries/ReportQueries.h"

namespace dcms::application {
namespace {

const char* kIndexDisclaimer =
    "Indicative purchasing-power index derived from settled DevCoin trades. "
    "It is not an exchange rate, a redemption promise, or a settlement price.";

std::string formatFixed(long double value, int places)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*Lf", places, value);
    return std::string(buffer);
}

Json::Value parseJsonObject(const std::string& text)
{
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors) ||
        !value.isObject())
        return Json::Value(Json::objectValue);
    return value;
}

std::optional<long double> parseDecimal(const std::optional<std::string>& text)
{
    if (!text || text->empty())
        return std::nullopt;
    return std::strtold(text->c_str(), nullptr);
}

}  // namespace

Json::Value supplyReport(const std::string& organizationId)
{
    const auto client = infrastructure::Database::client();

    std::int64_t member = 0;
    std::int64_t treasury = 0;
    std::int64_t escrow = 0;
    std::int64_t issuanceControl = 0;
    std::int64_t retirementControl = 0;

    auto balanceRows = infrastructure::repositories::ReportServiceRepository::selectWallets(client, organizationId);
    for (const auto& row : balanceRows)
    {
        const std::string kind = row["kind"].as<std::string>();
        const auto total = row["total"].as<std::int64_t>();
        if (kind == "MEMBER")
            member = total;
        else if (kind == "TREASURY")
            treasury = total;
        else if (kind == "ESCROW")
            escrow = total;
        else if (kind == "ISSUANCE_CONTROL")
            issuanceControl = total;
        else if (kind == "RETIREMENT_CONTROL")
            retirementControl = total;
    }

    std::int64_t issuance30d = 0;
    std::int64_t retirement30d = 0;
    auto flowRows = infrastructure::repositories::ReportServiceRepository::selectLedgerTransactions(client, organizationId);
    for (const auto& row : flowRows)
    {
        const std::string kind = row["kind"].as<std::string>();
        if (kind == "ISSUANCE")
            issuance30d = row["positive_total"].as<std::int64_t>();
        else if (kind == "RETIREMENT")
            retirement30d = row["negative_total"].as<std::int64_t>();
    }

    const std::int64_t outstanding = member + treasury + escrow;
    const std::int64_t retired = retirementControl;
    const std::int64_t grossIssued = outstanding + retired;
    const std::int64_t outstandingDelta =
        outstanding + issuanceControl + retirementControl;

    const std::int64_t unbalancedTransactions = infrastructure::queries::unbalancedLedgerTransactions(infrastructure::Database::client(), organizationId);

    const std::int64_t walletMismatches = infrastructure::queries::walletLedgerMismatches(infrastructure::Database::client(), organizationId);

    Json::Value report;
    Json::Value balances;
    balances["member"] = static_cast<Json::Int64>(member);
    balances["treasury"] = static_cast<Json::Int64>(treasury);
    balances["escrow"] = static_cast<Json::Int64>(escrow);
    balances["issuance_control"] = static_cast<Json::Int64>(issuanceControl);
    balances["retirement_control"] =
        static_cast<Json::Int64>(retirementControl);
    report["balances_dc_minor"] = balances;
    report["outstanding_dc_minor"] = static_cast<Json::Int64>(outstanding);
    report["circulating_dc_minor"] = static_cast<Json::Int64>(member);
    report["gross_issued_dc_minor"] =
        static_cast<Json::Int64>(grossIssued);
    report["retired_dc_minor"] = static_cast<Json::Int64>(retired);
    report["issuance_30d_dc_minor"] =
        static_cast<Json::Int64>(issuance30d);
    report["retirement_30d_dc_minor"] =
        static_cast<Json::Int64>(retirement30d);

    Json::Value counts;
    counts["wallets"] = static_cast<Json::Int64>(infrastructure::queries::countWallets(infrastructure::Database::client(), organizationId));
    counts["member_wallets"] = static_cast<Json::Int64>(infrastructure::queries::countMemberWallets(infrastructure::Database::client(), organizationId));
    counts["members"] = static_cast<Json::Int64>(infrastructure::queries::countMembers(infrastructure::Database::client(), organizationId));
    counts["ledger_transactions"] = static_cast<Json::Int64>(infrastructure::queries::countLedgerTransactions(infrastructure::Database::client(), organizationId));
    report["counts"] = counts;

    Json::Value reconciliation;
    reconciliation["entries_balanced"] =
        unbalancedTransactions == 0;
    reconciliation["unbalanced_transactions"] =
        static_cast<Json::Int64>(unbalancedTransactions);
    reconciliation["wallet_cache_mismatches"] =
        static_cast<Json::Int64>(walletMismatches);
    reconciliation["wallet_cache_matches_ledger"] = walletMismatches == 0;
    reconciliation["outstanding_delta"] =
        static_cast<Json::Int64>(outstandingDelta);
    report["reconciliation"] = reconciliation;
    return report;
}

Json::Value analyticsReport(const std::string& organizationId)
{
    const auto client = infrastructure::Database::client();
    Json::Value report;
    report["supply"] = supplyReport(organizationId);

    const std::int64_t circulating = report["supply"]["circulating_dc_minor"]
                                         .asInt64();
    const std::int64_t outstanding = report["supply"]["outstanding_dc_minor"]
                                         .asInt64();

    auto tradeRows = infrastructure::repositories::ReportServiceRepository::selectTrades(client, organizationId);
    const std::int64_t tradeCount = tradeRows[0]["trade_count"].as<std::int64_t>();
    const std::int64_t tradeVolume = tradeRows[0]["volume"].as<std::int64_t>();
    const std::int64_t tradeQuantity =
        tradeRows[0]["quantity"].as<std::int64_t>();

    if (circulating > 0)
        report["velocity_30d"] = formatFixed(
            static_cast<long double>(tradeVolume) /
                static_cast<long double>(circulating),
            4);
    else
        report["velocity_30d"] = Json::Value::null;
    report["trade_volume_30d_minor"] =
        static_cast<Json::Int64>(tradeVolume);

    auto balanceRows = infrastructure::repositories::ReportServiceRepository::selectMembers(client, organizationId);

    std::vector<std::int64_t> balances;
    balances.reserve(balanceRows.size());
    long double balanceTotal = 0.0L;
    for (const auto& row : balanceRows)
    {
        const auto balance = row["balance"].as<std::int64_t>();
        balances.push_back(balance);
        balanceTotal += static_cast<long double>(balance);
    }

    Json::Value memberBalances;
    if (balances.empty())
    {
        memberBalances["gini"] = Json::Value::null;
        memberBalances["hhi"] = Json::Value::null;
        memberBalances["member_count"] = 0;
        memberBalances["min"] = Json::Value::null;
        memberBalances["max"] = Json::Value::null;
        memberBalances["median"] = Json::Value::null;
    }
    else
    {
        const long double n = static_cast<long double>(balances.size());
        memberBalances["member_count"] =
            static_cast<Json::Int64>(balances.size());
        memberBalances["min"] =
            static_cast<Json::Int64>(balances.front());
        memberBalances["max"] =
            static_cast<Json::Int64>(balances.back());
        const std::size_t middle = balances.size() / 2;
        const long double median = balances.size() % 2 == 1
            ? static_cast<long double>(balances[middle])
            : (static_cast<long double>(balances[middle - 1]) +
               static_cast<long double>(balances[middle])) /
                2.0L;
        memberBalances["median"] = formatFixed(median, 4);

        if (balanceTotal > 0.0L)
        {
            long double giniSum = 0.0L;
            for (std::size_t index = 0; index < balances.size(); ++index)
            {
                giniSum += static_cast<long double>(index + 1) *
                           static_cast<long double>(balances[index]);
            }
            const long double gini =
                (2.0L * giniSum - (n + 1.0L) * balanceTotal) /
                (n * balanceTotal);
            memberBalances["gini"] = formatFixed(gini, 4);

            long double hhi = 0.0L;
            for (const auto balance : balances)
            {
                const long double share =
                    static_cast<long double>(balance) / balanceTotal * 100.0L;
                hhi += share * share;
            }
            memberBalances["hhi"] = formatFixed(hhi, 4);
        }
        else
        {
            memberBalances["gini"] = Json::Value::null;
            memberBalances["hhi"] = Json::Value::null;
        }
    }
    report["member_balances"] = memberBalances;

    Json::Value market;
    market["trade_count_30d"] = static_cast<Json::Int64>(tradeCount);
    market["volume_30d"] = static_cast<Json::Int64>(tradeVolume);
    if (tradeQuantity > 0)
        market["vwap_30d"] = formatFixed(
            static_cast<long double>(tradeVolume) /
                static_cast<long double>(tradeQuantity),
            4);
    else
        market["vwap_30d"] = Json::Value::null;

    auto bidRows = infrastructure::repositories::ReportServiceRepository::selectOrders(client, organizationId);
    auto askRows = infrastructure::repositories::ReportServiceRepository::selectOrders2(client, organizationId);
    const bool hasBid = !bidRows.empty();
    const bool hasAsk = !askRows.empty();
    const std::int64_t bidPrice =
        hasBid ? bidRows[0]["price"].as<std::int64_t>() : 0;
    const std::int64_t askPrice =
        hasAsk ? askRows[0]["price"].as<std::int64_t>() : 0;

    Json::Value depth;
    depth["best_bid_price"] =
        hasBid ? Json::Value(static_cast<Json::Int64>(bidPrice))
               : Json::Value::null;
    depth["best_bid_qty"] = hasBid
        ? Json::Value(static_cast<Json::Int64>(
              bidRows[0]["quantity"].as<std::int64_t>()))
        : Json::Value::null;
    depth["best_ask_price"] =
        hasAsk ? Json::Value(static_cast<Json::Int64>(askPrice))
               : Json::Value::null;
    depth["best_ask_qty"] = hasAsk
        ? Json::Value(static_cast<Json::Int64>(
              askRows[0]["quantity"].as<std::int64_t>()))
        : Json::Value::null;
    market["depth"] = depth;

    if (hasBid && hasAsk)
    {
        const long double midpoint =
            (static_cast<long double>(bidPrice) +
             static_cast<long double>(askPrice)) /
            2.0L;
        if (midpoint > 0.0L)
            market["spread_bps"] = formatFixed(
                (static_cast<long double>(askPrice) -
                 static_cast<long double>(bidPrice)) /
                    midpoint * 10000.0L,
                2);
        else
            market["spread_bps"] = Json::Value::null;
    }
    else
    {
        market["spread_bps"] = Json::Value::null;
    }
    report["market"] = market;

    auto assetRows = infrastructure::repositories::ReportServiceRepository::selectAssets(client, organizationId);
    const std::int64_t assetCount =
        assetRows[0]["asset_count"].as<std::int64_t>();
    const std::int64_t assetFmv = assetRows[0]["fmv"].as<std::int64_t>();
    const std::int64_t assetLiquidation =
        assetRows[0]["liquidation"].as<std::int64_t>();

    const std::int64_t acquisitions30d = infrastructure::queries::countAssetAcquisitions30d(infrastructure::Database::client(), organizationId);
    const std::int64_t completedAuctions30d = infrastructure::queries::countCompletedAuctions30d(infrastructure::Database::client(), organizationId);

    Json::Value inventory;
    inventory["club_asset_count"] =
        static_cast<Json::Int64>(assetCount);
    inventory["fmv_cents"] = static_cast<Json::Int64>(assetFmv);
    inventory["liquidation_cents"] =
        static_cast<Json::Int64>(assetLiquidation);
    if (assetCount > 0)
        inventory["turnover_30d"] = formatFixed(
            static_cast<long double>(acquisitions30d +
                                     completedAuctions30d) /
                static_cast<long double>(assetCount),
            4);
    else
        inventory["turnover_30d"] = Json::Value::null;
    inventory["turnover_basis"] =
        "units: completed auctions plus acquisitions over current inventory";
    report["inventory"] = inventory;

    auto snapshotRows = infrastructure::repositories::ReportServiceRepository::selectIndexSnapshots(client, organizationId);

    Json::Value index;
    index["indicative"] = true;
    index["disclaimer"] = kIndexDisclaimer;
    if (snapshotRows.empty())
    {
        index["latest"] = Json::Value::null;
    }
    else
    {
        const auto& row = snapshotRows[0];
        Json::Value snapshot;
        snapshot["id"] = row["id"].as<std::string>();
        snapshot["basket_version"] = row["basket_version"].as<int>();
        snapshot["computed_at"] = row["computed_at"].as<std::string>();
        snapshot["observation_count"] = static_cast<Json::Int64>(
            row["observation_count"].as<std::int64_t>());
        snapshot["category_count"] = static_cast<Json::Int64>(
            row["category_count"].as<std::int64_t>());
        snapshot["member_count"] = static_cast<Json::Int64>(
            row["member_count"].as<std::int64_t>());
        snapshot["stale"] = row["stale"].as<bool>();
        snapshot["dcpi_usd_cents_per_dc"] =
            row["dcpi_usd_cents_per_dc"].isNull()
                ? Json::Value::null
                : Json::Value(
                      row["dcpi_usd_cents_per_dc"].as<std::string>());
        snapshot["fisher_index_bps"] = row["fisher_index_bps"].isNull()
            ? Json::Value::null
            : Json::Value(static_cast<Json::Int64>(
                  row["fisher_index_bps"].as<std::int64_t>()));
        snapshot["vwap_minor"] = row["vwap_minor"].isNull()
            ? Json::Value::null
            : Json::Value(row["vwap_minor"].as<std::string>());
        snapshot["twap_minor"] = row["twap_minor"].isNull()
            ? Json::Value::null
            : Json::Value(row["twap_minor"].as<std::string>());
        index["latest"] = snapshot;
    }
    report["index"] = index;

    const std::optional<std::string> latestDcpi = snapshotRows.empty()
        ? std::nullopt
        : (snapshotRows[0]["dcpi_usd_cents_per_dc"].isNull()
               ? std::nullopt
               : std::optional<std::string>(
                     snapshotRows[0]["dcpi_usd_cents_per_dc"].as<std::string>()));
    const bool snapshotStale =
        !snapshotRows.empty() && snapshotRows[0]["stale"].as<bool>();

    std::optional<std::string> openingReference;
    auto openingRows = infrastructure::repositories::ReportServiceRepository::selectOrganizationSettings(client, organizationId);
    if (!openingRows.empty() && !openingRows[0]["reference"].isNull() &&
        openingRows[0]["reference"].as<std::string>() != "0")
        openingReference = openingRows[0]["reference"].as<std::string>();

    std::optional<long double> dcpi = parseDecimal(latestDcpi);
    std::string dcpiSource = "NONE";
    if (dcpi)
        dcpiSource = "LATEST_SNAPSHOT";
    else if (openingReference)
    {
        dcpi = parseDecimal(openingReference);
        if (dcpi)
            dcpiSource = "OPENING_REFERENCE";
    }

    Json::Value coverage;
    coverage["liquidation_usd_cents"] =
        static_cast<Json::Int64>(assetLiquidation);
    coverage["outstanding_dc_minor"] =
        static_cast<Json::Int64>(outstanding);
    coverage["dcpi"] = dcpi
        ? Json::Value(formatFixed(*dcpi, 4))
        : Json::Value::null;
    coverage["dcpi_source"] = dcpiSource;
    coverage["index_stale"] = snapshotStale;
    if (dcpi)
    {
        const long double outstandingUsd =
            static_cast<long double>(outstanding) * (*dcpi) / 100.0L;
        coverage["outstanding_usd_cents"] = static_cast<Json::Int64>(
            std::llround(outstandingUsd));
        if (outstandingUsd > 0.0L)
            coverage["coverage_ratio"] = formatFixed(
                static_cast<long double>(assetLiquidation) /
                    outstandingUsd,
                4);
        else
            coverage["coverage_ratio"] = Json::Value::null;
    }
    else
    {
        coverage["outstanding_usd_cents"] = Json::Value::null;
        coverage["coverage_ratio"] = Json::Value::null;
    }
    report["coverage_stress"] = coverage;

    Json::Value participation;
    participation["distinct_traders_30d"] = static_cast<Json::Int64>(
        infrastructure::queries::countDistinctTraders30d(infrastructure::Database::client(), organizationId));
    participation["active_members"] = static_cast<Json::Int64>(
        infrastructure::queries::countActiveMembers(infrastructure::Database::client(), organizationId));
    report["participation"] = participation;
    return report;
}

Json::Value auditReport(const std::string& organizationId,
                        int limit,
                        int offset)
{
    const int boundedLimit = limit < 1 ? 50 : (limit > 200 ? 200 : limit);
    const int boundedOffset = offset < 0 ? 0 : offset;

    const auto client = infrastructure::Database::client();
    const std::int64_t total = infrastructure::queries::countAuditEvents(infrastructure::Database::client(), organizationId);

    auto rows = infrastructure::repositories::ReportServiceRepository::selectAuditEvents(client, organizationId, boundedLimit, boundedOffset);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["seq"] = static_cast<Json::Int64>(row["seq"].as<std::int64_t>());
        item["event_type"] = row["event_type"].as<std::string>();
        item["actor_username"] = row["actor_username"].as<std::string>();
        item["reference_type"] = row["reference_type"].as<std::string>();
        item["reference_id"] = row["reference_id"].isNull()
            ? Json::Value::null
            : Json::Value(row["reference_id"].as<std::string>());
        Json::Value reference;
        reference["type"] = row["reference_type"].as<std::string>();
        reference["id"] = item["reference_id"];
        item["reference"] = reference;
        item["payload"] =
            parseJsonObject(row["payload"].as<std::string>());
        item["prev_hash"] = row["prev_hash"].as<std::string>();
        item["hash"] = row["hash"].as<std::string>();
        item["occurred_at_text"] = row["occurred_at_text"].as<std::string>();
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }

    Json::Value report;
    report["items"] = items;
    report["total"] = static_cast<Json::Int64>(total);
    report["limit"] = boundedLimit;
    report["offset"] = boundedOffset;
    report["chain"] =
        infrastructure::verifyAuditChain(organizationId, boundedLimit);
    return report;
}

Json::Value publicStatistics(const PublicOrganization& organization)
{
    const auto client = infrastructure::Database::client();
    Json::Value report;
    Json::Value organizationJson;
    organizationJson["name"] = organization.name;
    organizationJson["slug"] = organization.slug;
    organizationJson["deployment_profile"] = organization.deploymentProfile;
    report["organization"] = organizationJson;

    report["member_count"] = static_cast<Json::Int64>(infrastructure::queries::countActiveMembers(infrastructure::Database::client(), organization.id));

    const Json::Value supply = supplyReport(organization.id);
    report["outstanding_dc"] =
        supply["outstanding_dc_minor"].asInt64();
    report["circulating_dc"] =
        supply["circulating_dc_minor"].asInt64();

    report["club_asset_count"] = static_cast<Json::Int64>(infrastructure::queries::countClubAssets(infrastructure::Database::client(), organization.id));
    report["trade_count"] = static_cast<Json::Int64>(infrastructure::queries::countTrades(infrastructure::Database::client(), organization.id));
    report["disclosure_count"] = static_cast<Json::Int64>(infrastructure::queries::countDisclosures(infrastructure::Database::client(), organization.id));

    auto snapshotRows = infrastructure::repositories::ReportServiceRepository::selectIndexSnapshots2(client, organization.id);

    Json::Value index;
    index["indicative"] = true;
    index["disclaimer"] = kIndexDisclaimer;
    if (snapshotRows.empty())
    {
        index["snapshot"] = Json::Value::null;
        index["stale"] = Json::Value::null;
    }
    else
    {
        const auto& row = snapshotRows[0];
        Json::Value snapshot;
        snapshot["id"] = row["id"].as<std::string>();
        snapshot["basket_version"] = row["basket_version"].as<int>();
        snapshot["computed_at"] = row["computed_at"].as<std::string>();
        snapshot["observation_count"] = static_cast<Json::Int64>(
            row["observation_count"].as<std::int64_t>());
        snapshot["category_count"] = static_cast<Json::Int64>(
            row["category_count"].as<std::int64_t>());
        snapshot["member_count"] = static_cast<Json::Int64>(
            row["member_count"].as<std::int64_t>());
        snapshot["stale"] = row["stale"].as<bool>();
        snapshot["dcpi_usd_cents_per_dc"] =
            row["dcpi_usd_cents_per_dc"].isNull()
                ? Json::Value::null
                : Json::Value(
                      row["dcpi_usd_cents_per_dc"].as<std::string>());
        snapshot["fisher_index_bps"] = row["fisher_index_bps"].isNull()
            ? Json::Value::null
            : Json::Value(static_cast<Json::Int64>(
                  row["fisher_index_bps"].as<std::int64_t>()));
        index["snapshot"] = snapshot;
        index["stale"] = row["stale"].as<bool>();
    }
    report["index"] = index;
    return report;
}

Json::Value auditVerification(const std::string& organizationId, int limit)
{
    const int boundedLimit =
        limit < 1 ? 1000 : (limit > 10000 ? 10000 : limit);
    return infrastructure::verifyAuditChain(organizationId, boundedLimit);
}

}  // namespace dcms::application
