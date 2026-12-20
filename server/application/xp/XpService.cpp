#include "application/xp/XpService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <trantor/utils/Logger.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "domain/progression/XpPolicy.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/XpServiceRepository.h"

namespace dcms::application
{
namespace
{

using dcms::infrastructure::Row;
using infrastructure::Transaction;
using infrastructure::Database;

constexpr std::int64_t kGenesisDcMinor = 20000;
constexpr std::int64_t kGenesisXp = 300;

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

Json::Value optionalText(const Row& row, const std::string& column)
{
    if (row[column].isNull())
        return Json::Value::null;
    return Json::Value(row[column].as<std::string>());
}

std::int64_t settingsRate(infrastructure::Transaction& transaction, const std::string& organizationId,
                          std::int64_t* referenceUsdCents = nullptr)
{
    auto rows =
        infrastructure::repositories::XpServiceRepository::selectIndexSnapshots(transaction, organizationId);
    if (rows.empty())
        throw web::ApiError(409, "ORGANIZATION_NOT_CONFIGURED",
                            "Organization settings are not configured");
    if (referenceUsdCents != nullptr)
    {
        *referenceUsdCents = rows[0]["index_reference"].isNull()
                                 ? rows[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>()
                                 : rows[0]["index_reference"].as<std::int64_t>();
    }
    return rows[0]["xp_rate_milli"].as<std::int64_t>();
}

Json::Value conversionResponse(Transaction& transaction, const std::string& organizationId,
                               const std::string& conversionId)
{
    auto rows =
        infrastructure::repositories::XpServiceRepository::selectXpConversions(transaction, conversionId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "CONVERSION_NOT_FOUND", "Conversion not found");
    Json::Value result;
    result["id"] = rows[0]["id"].as<std::string>();
    result["dc_amount"] = number(rows[0]["dc_amount_minor"].as<std::int64_t>());
    result["rate_milli"] = number(rows[0]["rate_milli"].as<std::int64_t>());
    result["xp_amount"] = number(rows[0]["xp_amount"].as<std::int64_t>());
    result["earned"] = number(rows[0]["earned"].as<std::int64_t>());
    result["deterministic"] = number(rows[0]["deterministic"].as<std::int64_t>());
    result["created_at"] = rows[0]["created_at"].as<std::string>();
    return result;
}

} // namespace

void XpService::appendEvent(Transaction& transaction, const std::string& organizationId,
                            const std::string& memberId, std::int64_t earnedDelta,
                            std::int64_t deterministicDelta, const std::string& kind,
                            const std::string& description, const std::string& referenceType,
                            const std::string& referenceId, const std::string& createdBy,
                            std::int64_t* eventId)
{
    auto rows = [&]() {
        try
        {
            return infrastructure::repositories::XpServiceRepository::insertXpEvents(transaction, organizationId, memberId, earnedDelta, deterministicDelta, kind, description, referenceType, referenceId, createdBy);
        }
        catch (const std::exception& error)
        {
            LOG_ERROR << "xp event rejected member=" << memberId
                      << " earned_delta=" << earnedDelta
                      << " deterministic_delta=" << deterministicDelta
                      << " kind=" << kind << " reference=" << referenceType
                      << ":" << referenceId << " :: " << error.what();
            throw;
        }
    }();
    if (rows.empty())
        throw std::runtime_error("xp event insert failed");
    if (eventId != nullptr)
        *eventId = rows[0]["id"].as<std::int64_t>();
}

XpBalance XpService::lockedBalance(Transaction& transaction, const std::string& organizationId,
                                   const std::string& memberId)
{
    // Lock the member row first so all XP spenders serialize per member.
    infrastructure::repositories::XpServiceRepository::selectMembers(transaction, memberId, organizationId);
    auto rows = infrastructure::repositories::XpServiceRepository::selectXpBalances(transaction, organizationId, memberId);
    if (rows.empty())
        return {};
    XpBalance balance;
    balance.earned = rows[0]["earned"].as<std::int64_t>();
    balance.deterministic = rows[0]["deterministic"].as<std::int64_t>();
    return balance;
}

void XpService::spend(Transaction& transaction, const std::string& organizationId,
                      const std::string& memberId, std::int64_t priceXp, const std::string& kind,
                      const std::string& description, const std::string& referenceType,
                      const std::string& referenceId)
{
    if (priceXp <= 0)
        throw web::ApiError(400, "INVALID_FIELD", "price must be positive");
    const XpBalance balance = lockedBalance(transaction, organizationId, memberId);
    if (balance.earned + balance.deterministic < priceXp)
        throw web::ApiError(422, "INSUFFICIENT_XP", "Insufficient spendable XP");
    const std::int64_t deterministic = std::min<std::int64_t>(balance.deterministic, priceXp);
    const std::int64_t earned = priceXp - deterministic;
    appendEvent(transaction, organizationId, memberId, -earned, -deterministic, kind, description,
                referenceType, referenceId, memberId);
}

void XpService::spendEarned(Transaction& transaction, const std::string& organizationId,
                            const std::string& memberId, std::int64_t priceXp,
                            const std::string& kind, const std::string& description,
                            const std::string& referenceType, const std::string& referenceId)
{
    if (priceXp <= 0)
        throw web::ApiError(400, "INVALID_FIELD", "price must be positive");
    const XpBalance balance = lockedBalance(transaction, organizationId, memberId);
    if (balance.earned < priceXp)
        throw web::ApiError(422, "INSUFFICIENT_EARNED_XP",
                            "Randomized pulls require earned XP; deterministic-use XP "
                            "cannot fund them");
    appendEvent(transaction, organizationId, memberId, -priceXp, 0, kind, description,
                referenceType, referenceId, memberId);
}

bool XpService::grantGenesisIfNeeded(Transaction& transaction, const std::string& organizationId,
                                     const std::string& memberId, const std::string& actorMemberId)
{
    auto existing = infrastructure::repositories::XpServiceRepository::selectMemberActivations(transaction, organizationId, memberId);
    if (!existing.empty())
        return false;

    auto member = infrastructure::repositories::XpServiceRepository::selectMembers2(transaction, memberId, organizationId);
    if (member.empty())
        throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");

    const std::string issuanceWallet =
        systemWalletId(transaction, organizationId, "ISSUANCE_CONTROL");
    const std::string memberWallet = memberWalletId(transaction, organizationId, memberId);
    const std::string transactionId = postLedgerTransaction(
        transaction, {organizationId,
                      "ISSUANCE",
                      "Genesis allocation",
                      "GENESIS_MEMBER",
                      memberId,
                      actorMemberId,
                      {{issuanceWallet, -kGenesisDcMinor}, {memberWallet, kGenesisDcMinor}}});

    const std::string proposer = member[0]["treasury_member"].isNull()
                                     ? memberId
                                     : member[0]["treasury_member"].as<std::string>();
    auto proposal = infrastructure::repositories::XpServiceRepository::insertMonetaryProposals(transaction, organizationId, "Genesis allocation: " + member[0]["username"].as<std::string>(), "One-time opening allocation for a verified member.", "Creates the verified member opening position.", "Increases outstanding DC by 200", "Reference valuation applies; not a redemption promise.", kGenesisDcMinor, memberWallet, proposer, transactionId);
    if (proposal.empty())
        throw std::runtime_error("genesis proposal insert failed");

    std::int64_t xpEventId = 0;
    appendEvent(transaction, organizationId, memberId, kGenesisXp, 0, "GENESIS",
                "Genesis earned XP", "MEMBER_ACTIVATION", memberId, actorMemberId, &xpEventId);

    infrastructure::repositories::XpServiceRepository::insertMemberActivations(transaction, organizationId, memberId, transactionId, xpEventId, kGenesisDcMinor, kGenesisXp);

    Json::Value payload;
    payload["member_id"] = memberId;
    payload["dc_amount"] = number(kGenesisDcMinor);
    payload["xp_amount"] = number(kGenesisXp);
    payload["ledger_transaction_id"] = transactionId;
    payload["proposal_id"] = proposal[0]["id"].as<std::string>();
    infrastructure::appendAuditEvent(transaction, organizationId, actorMemberId, "GENESIS_GRANTED",
                                     "member", memberId, payload);

    NotificationService::notify(transaction, organizationId, memberId, "WELCOME",
                                "Welcome to the Developers' Club",
                                "Your opening allocation is 200 DC and 300 earned XP. "
                                "Three ordinary Archive pulls are ready to use.",
                                "member", memberId);
    return true;
}

Json::Value XpService::summary(const AuthContext& context, const std::string& memberUsername)
{
    std::string memberId = context.member.id;
    if (!memberUsername.empty() && memberUsername != context.member.username)
    {
        web::requireAnyRole(context, {"ADMIN", "AUDITOR", "EVALUATOR"});
        auto rows = infrastructure::repositories::XpServiceRepository::selectMembers3(Database::client(), context.member.organizationId, memberUsername);
        if (rows.empty())
            throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
        memberId = rows[0]["id"].as<std::string>();
    }

    auto rows = infrastructure::repositories::XpServiceRepository::selectSelectionVouchers(Database::client(), context.member.organizationId, memberId);
    if (rows.empty())
        throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");

    const auto earned = rows[0]["earned"].as<std::int64_t>();
    const auto deterministic = rows[0]["deterministic"].as<std::int64_t>();
    const auto verified = rows[0]["verified"].as<std::int64_t>();
    const auto level = domain::verifiedLevel(verified);

    Json::Value result;
    result["member_id"] = memberId;
    result["earned"] = number(earned);
    result["deterministic"] = number(deterministic);
    result["spendable"] = number(earned + deterministic);
    result["pull_eligible"] = number(earned);
    result["pulls_available"] = number(earned / 100);
    result["verified"] = number(verified);
    result["level"] = level;
    result["next_level_xp"] = number(domain::verifiedXpThreshold(level + 1));
    result["rate_milli"] = number(rows[0]["xp_rate_milli"].as<std::int64_t>());
    result["xp_per_dc"] = static_cast<double>(rows[0]["xp_rate_milli"].as<std::int64_t>()) / 1000.0;
    result["opening_reference_usd_cents_per_dc"] =
        number(rows[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>());
    result["vouchers"] = number(rows[0]["vouchers"].as<std::int64_t>());
    result["fragments"] = number(rows[0]["fragments"].as<std::int64_t>());
    result["ordinary_pulls"] = number(rows[0]["ordinary_pulls"].as<std::int64_t>());
    return result;
}

Json::Value XpService::history(const AuthContext& context, int limit, int offset)
{
    auto rows = infrastructure::repositories::XpServiceRepository::selectXpEvents(Database::client(), context.member.organizationId, context.member.id, limit, offset);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = number(row["id"].as<std::int64_t>());
        item["earned_delta"] = number(row["earned_delta"].as<std::int64_t>());
        item["deterministic_delta"] = number(row["deterministic_delta"].as<std::int64_t>());
        item["kind"] = row["kind"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["reference_type"] = row["reference_type"].as<std::string>();
        item["reference_id"] = optionalText(row, "reference_id");
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }
    auto totals = infrastructure::repositories::XpServiceRepository::selectXpEvents2(Database::client(), context.member.organizationId, context.member.id);
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value XpService::conversionQuote(const AuthContext& context, std::int64_t dcAmountMinor)
{
    auto rates = infrastructure::repositories::XpServiceRepository::selectIndexSnapshots2(Database::client(), context.member.organizationId);
    if (rates.empty())
        throw web::ApiError(409, "ORGANIZATION_NOT_CONFIGURED",
                            "Organization settings are not configured");
    const auto rateMilli = rates[0]["xp_rate_milli"].as<std::int64_t>();
    std::int64_t referenceCents =
        rates[0]["index_reference"].isNull()
            ? rates[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>()
            : rates[0]["index_reference"].as<std::int64_t>();
    auto rows = infrastructure::repositories::XpServiceRepository::selectXpBalances2(Database::client(), context.member.organizationId, context.member.id);
    const auto earned = rows.empty() ? 0 : rows[0]["earned"].as<std::int64_t>();
    const auto deterministic = rows.empty() ? 0 : rows[0]["deterministic"].as<std::int64_t>();
    const auto xp = domain::convertDcToXp(dcAmountMinor, static_cast<int>(rateMilli));

    Json::Value result;
    result["rate_milli"] = number(rateMilli);
    result["xp_per_dc"] = static_cast<double>(rateMilli) / 1000.0;
    result["dc_amount"] = number(dcAmountMinor);
    result["xp_amount"] = xp.has_value() ? number(*xp) : Json::Value::null;
    result["earned"] = number(earned);
    result["deterministic"] = number(deterministic);
    result["deterministic_after"] =
        xp.has_value() ? number(deterministic + *xp) : Json::Value::null;
    result["reference_usd_cents_per_dc"] = number(referenceCents);
    result["one_way"] = true;
    return result;
}

Json::Value XpService::convert(const AuthContext& context, const std::string& idempotencyKey,
                               std::int64_t dcAmountMinor, int expectedRateMilli)
{
    if (dcAmountMinor < 100 || dcAmountMinor % 100 != 0)
        throw web::ApiError(400, "INVALID_FIELD", "dc_amount must be whole DC");
    if (expectedRateMilli < domain::kMinimumXpRateMilli ||
        expectedRateMilli > domain::kMaximumXpRateMilli)
        throw web::ApiError(400, "INVALID_FIELD", "rate_milli is out of range");

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "xp_conversion", idempotencyKey);
            if (existing)
            {
                auto stored = infrastructure::repositories::XpServiceRepository::selectXpConversions2(transaction, *existing);
                if (stored.empty() ||
                    stored[0]["dc_amount_minor"].as<std::int64_t>() != dcAmountMinor ||
                    stored[0]["rate_milli"].as<std::int64_t>() != expectedRateMilli)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used for a "
                                        "different conversion");
                return conversionResponse(transaction, context.member.organizationId, *existing);
            }

            const auto rateMilli = settingsRate(transaction, context.member.organizationId);
            if (static_cast<int>(rateMilli) != expectedRateMilli)
                throw web::ApiError(409, "RATE_CHANGED",
                                    "The XP rate changed; review the new quote and confirm "
                                    "again");
            const auto xp = domain::convertDcToXp(dcAmountMinor, expectedRateMilli);
            if (!xp.has_value() || *xp <= 0)
                throw web::ApiError(422, "INVALID_CONVERSION", "The conversion produces no XP");

            const std::string memberWallet =
                memberWalletId(transaction, context.member.organizationId, context.member.id);
            const std::string treasuryWallet =
                systemWalletId(transaction, context.member.organizationId, "TREASURY");
            const bool memberFirst = memberWallet < treasuryWallet;
            const std::int64_t firstBalance = lockedWalletBalance(
                transaction, context.member.organizationId,
                memberFirst ? memberWallet : treasuryWallet);
            const std::int64_t secondBalance = lockedWalletBalance(
                transaction, context.member.organizationId,
                memberFirst ? treasuryWallet : memberWallet);
            if ((memberFirst ? firstBalance : secondBalance) < dcAmountMinor)
                throw web::ApiError(422, "INSUFFICIENT_FUNDS", "Insufficient available DC");

            const std::string ledgerTransactionId = postLedgerTransaction(
                transaction, {context.member.organizationId,
                              "TRANSFER",
                              "DC to XP conversion",
                              "XP_CONVERSION_MEMBER",
                              context.member.id,
                              context.member.id,
                              {{memberWallet, -dcAmountMinor}, {treasuryWallet, dcAmountMinor}}});

            std::int64_t xpEventId = 0;
            appendEvent(
                transaction, context.member.organizationId, context.member.id, 0, *xp, "CONVERSION",
                "Converted " + std::to_string(dcAmountMinor / 100) + " DC to XP",
                "XP_LEDGER_TRANSACTION", ledgerTransactionId, context.member.id, &xpEventId);

            auto inserted = infrastructure::repositories::XpServiceRepository::insertXpConversions(transaction, context.member.organizationId, context.member.id, dcAmountMinor, expectedRateMilli, *xp, ledgerTransactionId, xpEventId);
            if (inserted.empty())
                throw std::runtime_error("conversion insert failed");
            const std::string newConversionId = inserted[0]["id"].as<std::string>();

            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "xp_conversion", idempotencyKey,
                                        newConversionId);

            Json::Value payload;
            payload["dc_amount"] = number(dcAmountMinor);
            payload["xp_amount"] = number(*xp);
            payload["rate_milli"] = number(expectedRateMilli);
            payload["ledger_transaction_id"] = ledgerTransactionId;
            infrastructure::appendAuditEvent(transaction, context.member.organizationId,
                                             context.member.id, "XP_CONVERTED", "xp_conversion",
                                             newConversionId, payload);
            NotificationService::notify(transaction, context.member.organizationId,
                                        context.member.id, "XP_CONVERTED", "Conversion complete",
                                        std::to_string(dcAmountMinor / 100) + " DC became " +
                                            std::to_string(*xp) +
                                            " deterministic-use XP. This conversion is one way.",
                                        "xp_conversion", newConversionId);
            return conversionResponse(transaction, context.member.organizationId, newConversionId);
        });
}

Json::Value XpService::adjustRate(const AuthContext& context, const std::string& note)
{
    web::requireAnyRole(context, {"DMC_MEMBER", "ADMIN"});
    web::requireVerifiedMfa(context);
    if (note.size() > 500)
        throw web::ApiError(400, "INVALID_FIELD", "note is too long");

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto settings = infrastructure::repositories::XpServiceRepository::selectIndexSnapshots3(transaction, context.member.organizationId);
            if (settings.empty())
                throw web::ApiError(409, "ORGANIZATION_NOT_CONFIGURED",
                                    "Organization settings are not configured");
            const int currentRate =
                static_cast<int>(settings[0]["xp_rate_milli"].as<std::int64_t>());
            const double referenceCents =
                settings[0]["index_reference"].isNull()
                    ? static_cast<double>(
                          settings[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>())
                    : settings[0]["index_reference"].as<double>();
            const double referenceUsd = referenceCents / 100.0;

            auto totals = infrastructure::repositories::XpServiceRepository::selectXpEvents3(transaction, context.member.organizationId);
            auto age =
                infrastructure::repositories::XpServiceRepository::selectXpEvents4(transaction, context.member.organizationId);
            const double consumed =
                totals.empty() ? 0.0
                               : static_cast<double>(totals[0]["consumed"].as<std::int64_t>());
            const double issued =
                totals.empty() ? 0.0 : static_cast<double>(totals[0]["issued"].as<std::int64_t>());
            const bool reliable = age.empty() ? false : age[0]["has_history"].as<bool>();
            const int nextRate = domain::nextXpRateMilli(static_cast<int>(currentRate),
                                                         referenceUsd, consumed, issued, reliable);
            if (reliable && nextRate != currentRate)
            {
                infrastructure::repositories::XpServiceRepository::updateOrganizationSettings(transaction, context.member.organizationId, nextRate);
            }
            infrastructure::repositories::XpServiceRepository::insertXpRateHistory(transaction, context.member.organizationId, currentRate, nextRate, static_cast<std::int64_t>(std::llround(referenceUsd * 1000000.0)), static_cast<std::int64_t>(consumed), static_cast<std::int64_t>(issued), reliable, context.member.id, note);
            Json::Value payload;
            payload["previous_rate_milli"] = number(currentRate);
            payload["rate_milli"] = number(nextRate);
            payload["reference_usd"] = referenceUsd;
            payload["consumed_xp_28"] = number(static_cast<std::int64_t>(consumed));
            payload["issued_xp_28"] = number(static_cast<std::int64_t>(issued));
            payload["reliable_data"] = reliable;
            infrastructure::appendAuditEvent(transaction, context.member.organizationId,
                                             context.member.id, "XP_RATE_ADJUSTED",
                                             "xp_rate_history", "", payload);
            Json::Value result;
            result["previous_rate_milli"] = number(currentRate);
            result["rate_milli"] = number(nextRate);
            result["xp_per_dc"] = static_cast<double>(nextRate) / 1000.0;
            result["reference_usd"] = referenceUsd;
            result["consumed_xp_28"] = number(static_cast<std::int64_t>(consumed));
            result["issued_xp_28"] = number(static_cast<std::int64_t>(issued));
            result["reliable_data"] = reliable;
            result["changed"] = reliable && nextRate != currentRate;
            result["note"] = note;
            return result;
        });
}

} // namespace dcms::application
