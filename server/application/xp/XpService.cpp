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

namespace dcms::application
{
namespace
{

using drogon::orm::Row;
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
        transaction.execSqlSync("SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, "
                                "       (SELECT round(dcpi_usd_cents_per_dc)::bigint "
                                "        FROM index_snapshots s "
                                "        WHERE s.organization_id = settings.organization_id "
                                "          AND s.stale = false "
                                "          AND s.dcpi_usd_cents_per_dc IS NOT NULL "
                                "        ORDER BY computed_at DESC LIMIT 1) AS index_reference "
                                "FROM organization_settings settings WHERE organization_id = $1",
                                organizationId);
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
        transaction.execSqlSync("SELECT c.id::text AS id, c.dc_amount_minor, c.rate_milli, "
                                "       c.xp_amount, " +
                                    web::sqlUtc("c.created_at") +
                                    " AS created_at, b.earned, b.deterministic "
                                    "FROM xp_conversions c "
                                    "JOIN xp_balances b ON b.organization_id = c.organization_id "
                                    "  AND b.member_id = c.member_id "
                                    "WHERE c.id = $1 AND c.organization_id = $2",
                                conversionId, organizationId);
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
            return transaction.execSqlSync(
                "INSERT INTO xp_events "
                "(organization_id, member_id, earned_delta, deterministic_delta, kind, "
                " description, reference_type, reference_id, created_by) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, NULLIF($8, ''), "
                "        NULLIF($9, '')::uuid) RETURNING id",
                organizationId, memberId, earnedDelta, deterministicDelta, kind,
                description, referenceType, referenceId, createdBy);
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
    transaction.execSqlSync("SELECT 1 FROM members WHERE id = $1 AND "
                            "organization_id = $2 FOR UPDATE",
                            memberId, organizationId);
    auto rows = transaction.execSqlSync("SELECT earned, deterministic FROM xp_balances "
                                        "WHERE organization_id = $1 AND member_id = $2 FOR UPDATE",
                                        organizationId, memberId);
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
    auto existing = transaction.execSqlSync("SELECT 1 FROM member_activations "
                                            "WHERE organization_id = $1 AND member_id = $2",
                                            organizationId, memberId);
    if (!existing.empty())
        return false;

    auto member = transaction.execSqlSync(
        "SELECT m.id::text AS id, m.username, "
        "       (SELECT id::text FROM members "
        "        WHERE organization_id = m.organization_id "
        "          AND username = '__treasury__') AS treasury_member "
        "FROM members m WHERE m.id = $1 AND m.organization_id = $2 FOR UPDATE",
        memberId, organizationId);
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
    auto proposal = transaction.execSqlSync(
        "INSERT INTO monetary_proposals "
        "(organization_id, kind, category, status, title, rationale, "
        " financial_impact, supply_change, purchasing_power_impact, amount, "
        " recipient_wallet_id, proposer_member_id, decided_at, "
        " executed_transaction_id, effective_date) "
        "VALUES ($1, 'ISSUANCE', 'GENESIS', 'EXECUTED', $2, $3, $4, $5, $6, "
        "        $7, $8, $9, now(), $10, current_date) RETURNING id::text",
        organizationId, "Genesis allocation: " + member[0]["username"].as<std::string>(),
        "One-time opening allocation for a verified member.",
        "Creates the verified member opening position.", "Increases outstanding DC by 200",
        "Reference valuation applies; not a redemption promise.", kGenesisDcMinor, memberWallet,
        proposer, transactionId);
    if (proposal.empty())
        throw std::runtime_error("genesis proposal insert failed");

    std::int64_t xpEventId = 0;
    appendEvent(transaction, organizationId, memberId, kGenesisXp, 0, "GENESIS",
                "Genesis earned XP", "MEMBER_ACTIVATION", memberId, actorMemberId, &xpEventId);

    transaction.execSqlSync("INSERT INTO member_activations "
                            "(organization_id, member_id, ledger_transaction_id, xp_event_id, "
                            " dc_amount_minor, xp_amount) VALUES ($1, $2, $3, $4, $5, $6)",
                            organizationId, memberId, transactionId, xpEventId, kGenesisDcMinor,
                            kGenesisXp);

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
        auto rows = Database::client().execSqlSync(
            "SELECT id::text FROM members WHERE organization_id = $1 "
            "AND lower(username) = lower($2)",
            context.member.organizationId, memberUsername);
        if (rows.empty())
            throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
        memberId = rows[0]["id"].as<std::string>();
    }

    auto rows = Database::client().execSqlSync(
        "SELECT COALESCE(b.earned, 0) AS earned, "
        "       COALESCE(b.deterministic, 0) AS deterministic, "
        "       COALESCE(v.total, 0) AS verified, "
        "       settings.xp_rate_milli, "
        "       settings.opening_reference_usd_cents_per_dc, "
        "       (SELECT COUNT(*) FROM selection_vouchers sv "
        "        WHERE sv.organization_id = $1 AND sv.member_id = $2 "
        "          AND sv.redeemed_at IS NULL) AS vouchers, "
        "       COALESCE((SELECT fragments FROM fragment_balances f "
        "        WHERE f.organization_id = $1 AND f.member_id = $2), 0) "
        "        AS fragments, "
        "       COALESCE((SELECT ordinary_pulls FROM pull_counters pc "
        "        WHERE pc.organization_id = $1 AND pc.member_id = $2), 0) "
        "        AS ordinary_pulls "
        "FROM members m "
        "CROSS JOIN organization_settings settings "
        "LEFT JOIN xp_balances b ON b.organization_id = m.organization_id "
        "  AND b.member_id = m.id "
        "LEFT JOIN verified_experience v ON v.organization_id = m.organization_id "
        "  AND v.member_id = m.id "
        "WHERE m.id = $2 AND m.organization_id = $1 "
        "AND settings.organization_id = $1",
        context.member.organizationId, memberId);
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
    auto rows = Database::client().execSqlSync(
        "SELECT id, earned_delta, deterministic_delta, kind, description, "
        "       reference_type, reference_id::text AS reference_id, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM xp_events "
            "WHERE organization_id = $1 AND member_id = $2 "
            "ORDER BY id DESC LIMIT $3::int OFFSET $4::int",
        context.member.organizationId, context.member.id, limit, offset);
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
    auto totals = Database::client().execSqlSync("SELECT COUNT(*) AS total FROM xp_events "
                                                  "WHERE organization_id = $1 AND member_id = $2",
                                                  context.member.organizationId, context.member.id);
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value XpService::conversionQuote(const AuthContext& context, std::int64_t dcAmountMinor)
{
    auto rates = Database::client().execSqlSync(
        "SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, "
        "       (SELECT round(dcpi_usd_cents_per_dc)::bigint "
        "        FROM index_snapshots s "
        "        WHERE s.organization_id = settings.organization_id "
        "          AND s.stale = false "
        "          AND s.dcpi_usd_cents_per_dc IS NOT NULL "
        "        ORDER BY computed_at DESC LIMIT 1) AS index_reference "
        "FROM organization_settings settings WHERE organization_id = $1",
        context.member.organizationId);
    if (rates.empty())
        throw web::ApiError(409, "ORGANIZATION_NOT_CONFIGURED",
                            "Organization settings are not configured");
    const auto rateMilli = rates[0]["xp_rate_milli"].as<std::int64_t>();
    std::int64_t referenceCents =
        rates[0]["index_reference"].isNull()
            ? rates[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>()
            : rates[0]["index_reference"].as<std::int64_t>();
    auto rows = Database::client().execSqlSync(
        "SELECT COALESCE(earned, 0) AS earned, "
        "COALESCE(deterministic, 0) AS deterministic "
        "FROM xp_balances WHERE organization_id = $1 AND member_id = $2",
        context.member.organizationId, context.member.id);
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
                auto stored = transaction.execSqlSync("SELECT dc_amount_minor, rate_milli "
                                                      "FROM xp_conversions WHERE id = $1",
                                                      *existing);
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
            auto wallet = transaction.execSqlSync("SELECT balance FROM wallets WHERE id = $1 AND "
                                                  "organization_id = $2 FOR UPDATE",
                                                  memberWallet, context.member.organizationId);
            if (wallet.empty())
                throw web::ApiError(422, "WALLET_NOT_FOUND", "Member wallet not found");
            if (wallet[0]["balance"].as<std::int64_t>() < dcAmountMinor)
                throw web::ApiError(422, "INSUFFICIENT_FUNDS", "Insufficient available DC");

            const std::string treasuryWallet =
                systemWalletId(transaction, context.member.organizationId, "TREASURY");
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

            auto inserted = transaction.execSqlSync(
                "INSERT INTO xp_conversions "
                "(organization_id, member_id, dc_amount_minor, rate_milli, "
                " xp_amount, ledger_transaction_id, xp_event_id) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7) RETURNING id::text",
                context.member.organizationId, context.member.id, dcAmountMinor, expectedRateMilli,
                *xp, ledgerTransactionId, xpEventId);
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
            auto settings = transaction.execSqlSync(
                "SELECT xp_rate_milli, opening_reference_usd_cents_per_dc, "
                "       (SELECT dcpi_usd_cents_per_dc::float8 "
                "        FROM index_snapshots s "
                "        WHERE s.organization_id = settings.organization_id "
                "          AND s.stale = false "
                "          AND s.dcpi_usd_cents_per_dc IS NOT NULL "
                "        ORDER BY computed_at DESC LIMIT 1) AS index_reference, "
                "       (SELECT min(created_at) FROM xp_events e "
                "        WHERE e.organization_id = settings.organization_id) "
                "        AS first_event "
                "FROM organization_settings settings "
                "WHERE organization_id = $1 FOR UPDATE",
                context.member.organizationId);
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

            auto totals = transaction.execSqlSync(
                "SELECT "
                "COALESCE(SUM(CASE WHEN earned_delta + deterministic_delta < 0 "
                "  THEN -(earned_delta + deterministic_delta) ELSE 0 END), 0) "
                "  AS consumed, "
                "COALESCE(SUM(CASE WHEN earned_delta + deterministic_delta > 0 "
                "  THEN earned_delta + deterministic_delta ELSE 0 END), 0) "
                "  AS issued "
                "FROM xp_events WHERE organization_id = $1 "
                "AND created_at > now() - interval '28 days'",
                context.member.organizationId);
            auto age =
                transaction.execSqlSync("SELECT (min(created_at) IS NOT NULL AND "
                                        "        min(created_at) <= now() - interval '7 days') "
                                        "       AS has_history "
                                        "FROM xp_events WHERE organization_id = $1",
                                        context.member.organizationId);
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
                transaction.execSqlSync("UPDATE organization_settings SET xp_rate_milli = $2, "
                                        "xp_rate_updated_at = now() WHERE organization_id = $1",
                                        context.member.organizationId, nextRate);
            }
            transaction.execSqlSync(
                "INSERT INTO xp_rate_history "
                "(organization_id, previous_rate_milli, rate_milli, "
                " reference_usd_micro, consumed_xp_28, issued_xp_28, "
                " reliable_data, method_version, approved_by, note) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, '1', $8, $9) "
                "RETURNING id",
                context.member.organizationId, currentRate, nextRate,
                static_cast<std::int64_t>(std::llround(referenceUsd * 1000000.0)),
                static_cast<std::int64_t>(consumed), static_cast<std::int64_t>(issued), reliable,
                context.member.id, note);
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
