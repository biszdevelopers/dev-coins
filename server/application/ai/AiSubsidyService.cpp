#include "application/ai/AiSubsidyService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <string>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/ai/AiSubsidy.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

using drogon::orm::Row;
using infrastructure::Transaction;
using infrastructure::Database;

bool looksLikeId(const std::string& value)
{
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return true;
    if (value.size() != 36)
        return false;
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (value[index] != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }
    return true;
}

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool reviewer(const AuthContext& context)
{
    return context.member.hasRole("BOUNTY_REVIEWER") ||
           context.member.hasRole("ADMIN") ||
           context.member.hasRole("EVALUATOR");
}

Json::Value modelJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["provider"] = row["provider"].as<std::string>();
    item["model_name"] = row["model_name"].as<std::string>();
    item["model_version"] = row["model_version"].as<std::string>();
    item["billing_period"] = row["billing_period"].as<std::string>();
    item["input_price_micro_per_mtok"] =
        number(row["input_price_micro_per_mtok"].as<std::int64_t>());
    item["output_price_micro_per_mtok"] =
        number(row["output_price_micro_per_mtok"].as<std::int64_t>());
    item["cached_input_price_micro_per_mtok"] =
        number(row["cached_input_price_micro_per_mtok"].as<std::int64_t>());
    item["reasoning_price_micro_per_unit"] =
        number(row["reasoning_price_micro_per_unit"].as<std::int64_t>());
    item["tool_price_micro_per_unit"] =
        number(row["tool_price_micro_per_unit"].as<std::int64_t>());
    item["discount_bps"] = number(row["discount_bps"].as<std::int64_t>());
    item["credit_micro"] = number(row["credit_micro"].as<std::int64_t>());
    item["official_reference"] = row["official_reference"].as<std::string>();
    item["active"] = row["active"].as<bool>();
    item["notes"] = row["notes"].as<std::string>();
    item["effective_from"] = row["effective_from"].as<std::string>();
    return item;
}

Json::Value claimJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["bounty_id"] = row["bounty_id"].as<std::string>();
    item["bounty_title"] = row["bounty_title"].as<std::string>();
    item["submission_id"] = row["submission_id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["member_username"] = row["member_username"].as<std::string>();
    item["provider"] = row["provider"].as<std::string>();
    item["model_name"] = row["model_name"].as<std::string>();
    item["model_version"] = row["model_version"].as<std::string>();
    item["period_start"] = row["period_start"].as<std::string>();
    item["period_end"] = row["period_end"].as<std::string>();
    item["input_tokens"] = number(row["input_tokens"].as<std::int64_t>());
    item["output_tokens"] = number(row["output_tokens"].as<std::int64_t>());
    item["cached_input_tokens"] =
        number(row["cached_input_tokens"].as<std::int64_t>());
    item["reasoning_units"] =
        number(row["reasoning_units"].as<std::int64_t>());
    item["tool_units"] = number(row["tool_units"].as<std::int64_t>());
    item["tool_cost_micro"] =
        number(row["tool_cost_micro"].as<std::int64_t>());
    item["discount_micro"] = number(row["discount_micro"].as<std::int64_t>());
    item["evidence"] = row["evidence"].as<std::string>();
    item["explanation"] = row["explanation"].as<std::string>();
    item["functionality"] = number(row["functionality"].as<std::int64_t>());
    item["quality"] = number(row["quality"].as<std::int64_t>());
    item["understanding"] =
        number(row["understanding"].as<std::int64_t>());
    item["quality_score"] = row["quality_score"].as<std::string>();
    item["actual_cost_micro"] =
        number(row["actual_cost_micro"].as<std::int64_t>());
    item["comparator_cost_micro"] =
        number(row["comparator_cost_micro"].as<std::int64_t>());
    item["recognized_cost_micro"] =
        number(row["recognized_cost_micro"].as<std::int64_t>());
    item["reference_usd_micro_per_dc"] =
        number(row["reference_usd_micro_per_dc"].as<std::int64_t>());
    item["base_reward"] = number(row["base_reward_minor"].as<std::int64_t>());
    item["subsidy_ceiling"] =
        number(row["subsidy_ceiling_minor"].as<std::int64_t>());
    item["subsidy"] = number(row["subsidy_minor"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["ledger_transaction_id"] =
        row["ledger_transaction_id"].isNull()
            ? Json::Value::null
            : Json::Value(row["ledger_transaction_id"].as<std::string>());
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["reviewer_username"] = row["reviewer_username"].isNull()
                                    ? Json::Value::null
                                    : Json::Value(
                                          row["reviewer_username"].as<std::string>());
    item["created_at"] = row["created_at"].as<std::string>();
    if (row["decided_at"].isNull())
        item["decided_at"] = Json::Value::null;
    else
        item["decided_at"] = row["decided_at"].as<std::string>();
    return item;
}

std::string claimSelect()
{
    return "SELECT c.id::text AS id, c.bounty_id::text AS bounty_id, "
           "b.title AS bounty_title, c.submission_id::text AS submission_id, "
           "c.member_id::text AS member_id, m.username AS member_username, "
           "model.provider, model.model_name, model.model_version, "
           "c.period_start::text AS period_start, "
           "c.period_end::text AS period_end, c.input_tokens, c.output_tokens, "
           "c.cached_input_tokens, c.reasoning_units, c.tool_units, "
           "c.tool_cost_micro, c.discount_micro, c.evidence, c.explanation, "
           "c.functionality, c.quality, c.understanding, "
           "c.comparator_model_id::text AS comparator_model_id, "
           "c.quality_score::text AS quality_score, c.actual_cost_micro, "
           "c.comparator_cost_micro, c.recognized_cost_micro, "
           "c.reference_usd_micro_per_dc, c.base_reward_minor, "
           "c.subsidy_ceiling_minor, c.subsidy_minor, c.status, "
           "c.ledger_transaction_id::text AS ledger_transaction_id, "
           "c.decision_note, reviewer.username AS reviewer_username, " +
           web::sqlUtc("c.created_at") + " AS created_at, " +
           web::sqlUtc("c.decided_at") +
           " AS decided_at FROM ai_claims c "
           "JOIN bounties b ON b.id = c.bounty_id "
           "JOIN members m ON m.id = c.member_id "
           "JOIN ai_models model ON model.id = c.model_id "
           "LEFT JOIN members reviewer ON reviewer.id = c.reviewer_member_id ";
}

Row loadClaim(Transaction& transaction,
              const std::string& organizationId,
              const std::string& claimId,
              bool lock)
{
    std::string sql = claimSelect() +
                      "WHERE c.id = $1 AND c.organization_id = $2";
    if (lock)
        sql += " FOR UPDATE OF c";
    auto rows = transaction.execSqlSync(sql, claimId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
    return rows[0];
}

std::int64_t parsePrice(const Json::Value& body, const std::string& field)
{
    if (!body.isMember(field) || body[field].isNull())
        return 0;
    return web::requireInt64(body, field, 0);
}

domain::AiPrice priceFromRow(const Row& row)
{
    domain::AiPrice price;
    price.inputMicroPerMtok =
        row["input_price_micro_per_mtok"].as<std::int64_t>();
    price.outputMicroPerMtok =
        row["output_price_micro_per_mtok"].as<std::int64_t>();
    price.cachedInputMicroPerMtok =
        row["cached_input_price_micro_per_mtok"].as<std::int64_t>();
    price.reasoningMicroPerUnit =
        row["reasoning_price_micro_per_unit"].as<std::int64_t>();
    price.toolMicroPerUnit =
        row["tool_price_micro_per_unit"].as<std::int64_t>();
    price.discountBps = row["discount_bps"].as<int>();
    price.creditMicro = row["credit_micro"].as<std::int64_t>();
    return price;
}

std::int64_t referencePriceMicro(Transaction& transaction,
                                 const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT COALESCE("
        "  (SELECT (dcpi_usd_cents_per_dc * 10000)::bigint "
        "   FROM index_snapshots s WHERE s.organization_id = $1 "
        "   AND s.stale = false AND s.dcpi_usd_cents_per_dc IS NOT NULL "
        "   ORDER BY computed_at DESC LIMIT 1),"
        "  (SELECT opening_reference_usd_cents_per_dc * 10000 "
        "   FROM organization_settings WHERE organization_id = $1)"
        ") AS reference",
        organizationId);
    const auto reference =
        rows.empty() ? 0 : rows[0]["reference"].as<std::int64_t>();
    if (reference <= 0)
        throw web::ApiError(
            422, "REFERENCE_PRICE_UNAVAILABLE",
            "No valid USD reference per DC is available for the claim");
    return reference;
}

domain::AiUsage usageFromClaim(const Row& row)
{
    domain::AiUsage usage;
    usage.inputTokens = row["input_tokens"].as<std::int64_t>();
    usage.outputTokens = row["output_tokens"].as<std::int64_t>();
    usage.cachedInputTokens = row["cached_input_tokens"].as<std::int64_t>();
    usage.reasoningUnits = row["reasoning_units"].as<std::int64_t>();
    usage.toolUnits = row["tool_units"].as<std::int64_t>();
    usage.toolCostMicro = row["tool_cost_micro"].as<std::int64_t>();
    usage.discountMicro = row["discount_micro"].as<std::int64_t>();
    return usage;
}

Json::Value calculateClaim(Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& claimId)
{
    auto row = transaction.execSqlSync(
        "SELECT c.*, model.input_price_micro_per_mtok, "
        "model.output_price_micro_per_mtok, "
        "model.cached_input_price_micro_per_mtok, "
        "model.reasoning_price_micro_per_unit, "
        "model.tool_price_micro_per_unit, model.discount_bps, "
        "model.credit_micro, "
        "comparator.input_price_micro_per_mtok AS c_input, "
        "comparator.output_price_micro_per_mtok AS c_output, "
        "comparator.cached_input_price_micro_per_mtok AS c_cached, "
        "comparator.reasoning_price_micro_per_unit AS c_reasoning, "
        "comparator.tool_price_micro_per_unit AS c_tool, "
        "comparator.discount_bps AS c_discount, "
        "comparator.credit_micro AS c_credit "
        "FROM ai_claims c JOIN ai_models model ON model.id = c.model_id "
        "LEFT JOIN ai_models comparator ON comparator.id = c.comparator_model_id "
        "WHERE c.id = $1 AND c.organization_id = $2 FOR UPDATE OF c",
        claimId,
        organizationId);
    if (row.empty())
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");

    const domain::AiUsage usage = usageFromClaim(row[0]);
    const domain::AiPrice price = priceFromRow(row[0]);
    const auto actual = domain::actualAiCostMicro(usage, price);
    std::int64_t comparatorCost = actual;
    if (!row[0]["comparator_model_id"].isNull())
    {
        domain::AiPrice comparatorPrice;
        comparatorPrice.inputMicroPerMtok =
            row[0]["c_input"].as<std::int64_t>();
        comparatorPrice.outputMicroPerMtok =
            row[0]["c_output"].as<std::int64_t>();
        comparatorPrice.cachedInputMicroPerMtok =
            row[0]["c_cached"].as<std::int64_t>();
        comparatorPrice.reasoningMicroPerUnit =
            row[0]["c_reasoning"].as<std::int64_t>();
        comparatorPrice.toolMicroPerUnit =
            row[0]["c_tool"].as<std::int64_t>();
        comparatorPrice.discountBps = row[0]["c_discount"].as<int>();
        comparatorPrice.creditMicro = row[0]["c_credit"].as<std::int64_t>();
        comparatorCost = domain::comparatorAiCostMicro(usage, comparatorPrice);
    }
    const auto recognized =
        std::max<std::int64_t>(0, actual - comparatorCost);
    const int functionality = row[0]["functionality"].as<int>();
    const int quality = row[0]["quality"].as<int>();
    const int understanding = row[0]["understanding"].as<int>();
    const double normalized =
        domain::normalizedCoreQuality(functionality, quality, understanding);
    const double ceiling = domain::qualitySubsidyCeiling(normalized);
    const auto subsidy = domain::aiSubsidyMinorUnits(
        row[0]["base_reward_minor"].as<std::int64_t>(),
        ceiling,
        recognized,
        row[0]["reference_usd_micro_per_dc"].as<std::int64_t>());

    transaction.execSqlSync(
        "UPDATE ai_claims SET actual_cost_micro = $3, "
        "comparator_cost_micro = $4, recognized_cost_micro = $5, "
        "quality_score = $6, subsidy_ceiling_minor = $7, subsidy_minor = $8 "
        "WHERE id = $1 AND organization_id = $2",
        claimId,
        organizationId,
        actual,
        comparatorCost,
        recognized,
        normalized,
        static_cast<std::int64_t>(std::floor(
            static_cast<double>(row[0]["base_reward_minor"].as<std::int64_t>()) *
            ceiling)),
        subsidy);

    Json::Value result;
    result["actual_cost_micro"] = number(actual);
    result["comparator_cost_micro"] = number(comparatorCost);
    result["recognized_cost_micro"] = number(recognized);
    result["quality_score"] = normalized;
    result["quality_ceiling"] = ceiling;
    result["subsidy"] = number(subsidy);
    result["subsidy_xp"] = number(domain::aiSubsidyXp(subsidy));
    result["reference_usd_micro_per_dc"] =
        number(row[0]["reference_usd_micro_per_dc"].as<std::int64_t>());
    result["base_reward"] =
        number(row[0]["base_reward_minor"].as<std::int64_t>());
    return result;
}

Json::Value claimDetail(Transaction& transaction,
                        const AuthContext& context,
                        const std::string& claimId)
{
    Json::Value calculation =
        calculateClaim(transaction, context.member.organizationId, claimId);
    const Row row = loadClaim(
        transaction, context.member.organizationId, claimId, false);
    Json::Value result;
    result["claim"] = claimJson(row);
    result["calculation"] = calculation;
    return result;
}

}  // namespace

Json::Value AiSubsidyService::models(const AuthContext& context)
{
    auto rows = Database::client().execSqlSync(
        "SELECT id::text AS id, provider, model_name, model_version, "
        "billing_period, input_price_micro_per_mtok, "
        "output_price_micro_per_mtok, cached_input_price_micro_per_mtok, "
        "reasoning_price_micro_per_unit, tool_price_micro_per_unit, "
        "discount_bps, credit_micro, official_reference, active, notes, " +
            web::sqlUtc("effective_from") +
            " AS effective_from FROM ai_models ORDER BY provider, model_name, "
            "model_version");
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(modelJson(row));
    Json::Value result;
    result["items"] = items;
    (void)context;
    return result;
}

Json::Value AiSubsidyService::eligibility(const AuthContext& context)
{
    auto submissions = Database::client().execSqlSync(
        "SELECT s.id::text AS submission_id, s.bounty_id::text AS bounty_id, "
        "b.title, rg.amount AS reward, b.reward_min, b.reward_max, "
        "(SELECT r.id::text FROM reviews r WHERE r.submission_id = s.id "
        " AND r.decision = 'ACCEPTED' ORDER BY r.created_at DESC LIMIT 1) "
        " AS review_id "
        "FROM submissions s JOIN bounties b ON b.id = s.bounty_id "
        "JOIN reward_grants rg ON rg.submission_id = s.id "
        "WHERE s.organization_id = $1 AND s.member_id = $2 "
        "AND s.status = 'ACCEPTED' ORDER BY s.created_at DESC",
        context.member.organizationId,
        context.member.id);
    Json::Value submissionItems(Json::arrayValue);
    for (const auto& row : submissions)
    {
        Json::Value item;
        item["submission_id"] = row["submission_id"].as<std::string>();
        item["bounty_id"] = row["bounty_id"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["reward"] = number(row["reward"].as<std::int64_t>());
        item["reward_min"] = number(row["reward_min"].as<std::int64_t>());
        item["reward_max"] = number(row["reward_max"].as<std::int64_t>());
        item["review_id"] = row["review_id"].isNull()
                                ? Json::Value::null
                                : Json::Value(row["review_id"].as<std::string>());
        submissionItems.append(item);
    }
    auto modelRows = Database::client().execSqlSync(
        "SELECT id::text AS id, provider, model_name, model_version, "
        "input_price_micro_per_mtok, output_price_micro_per_mtok "
        "FROM ai_models WHERE active ORDER BY provider, model_name");
    Json::Value models(Json::arrayValue);
    for (const auto& row : modelRows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["provider"] = row["provider"].as<std::string>();
        item["model_name"] = row["model_name"].as<std::string>();
        item["model_version"] = row["model_version"].as<std::string>();
        item["input_price_micro_per_mtok"] =
            number(row["input_price_micro_per_mtok"].as<std::int64_t>());
        item["output_price_micro_per_mtok"] =
            number(row["output_price_micro_per_mtok"].as<std::int64_t>());
        models.append(item);
    }
    auto envelopes = Database::client().execSqlSync(
        "SELECT id::text AS id, title, amount, envelope_consumed, "
        "(amount - envelope_consumed) AS remaining "
        "FROM monetary_proposals WHERE organization_id = $1 "
        "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' "
        "AND amount IS NOT NULL AND amount > envelope_consumed "
        "ORDER BY created_at DESC",
        context.member.organizationId);
    Json::Value envelopeItems(Json::arrayValue);
    for (const auto& row : envelopes)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["remaining"] = number(row["remaining"].as<std::int64_t>());
        envelopeItems.append(item);
    }
    Json::Value result;
    result["submissions"] = submissionItems;
    result["models"] = models;
    result["envelopes"] = envelopeItems;
    result["is_reviewer"] = reviewer(context);
    return result;
}

Json::Value AiSubsidyService::createModel(const AuthContext& context,
                                          const Json::Value& body)
{
    web::requireAnyRole(context, {"ADMIN", "DMC_MEMBER"});
    const std::string provider = web::requireString(body, "provider", 100);
    const std::string modelName = web::requireString(body, "model_name", 120);
    const std::string modelVersion =
        web::optionalString(body, "model_version");
    const std::string billingPeriod =
        web::optionalString(body, "billing_period", "PAY_AS_YOU_GO");
    const std::string official =
        web::optionalString(body, "official_reference");
    const std::string notes = web::optionalString(body, "notes");
    auto rows = Database::client().execSqlSync(
        "INSERT INTO ai_models "
        "(provider, model_name, model_version, billing_period, "
        " input_price_micro_per_mtok, output_price_micro_per_mtok, "
        " cached_input_price_micro_per_mtok, reasoning_price_micro_per_unit, "
        " tool_price_micro_per_unit, discount_bps, credit_micro, "
        " official_reference, notes, created_by) "
        "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14) "
        "RETURNING id::text AS id, provider, model_name, model_version, "
        "billing_period, input_price_micro_per_mtok, "
        "output_price_micro_per_mtok, cached_input_price_micro_per_mtok, "
        "reasoning_price_micro_per_unit, tool_price_micro_per_unit, "
        "discount_bps, credit_micro, official_reference, active, notes, " +
            web::sqlUtc("effective_from") + " AS effective_from",
        provider,
        modelName,
        modelVersion,
        billingPeriod,
        parsePrice(body, "input_price_micro_per_mtok"),
        parsePrice(body, "output_price_micro_per_mtok"),
        parsePrice(body, "cached_input_price_micro_per_mtok"),
        parsePrice(body, "reasoning_price_micro_per_unit"),
        parsePrice(body, "tool_price_micro_per_unit"),
        static_cast<int>(web::optionalInt64(body, "discount_bps", 0)),
        web::optionalInt64(body, "credit_micro", 0),
        official,
        notes,
        context.member.id);
    Json::Value result;
    result["model"] = modelJson(rows[0]);
    return result;
}

Json::Value AiSubsidyService::claims(const AuthContext& context,
                                     const std::string& status,
                                     int limit,
                                     int offset)
{
    const bool privileged = reviewer(context);
    std::string sql = claimSelect() +
                      "WHERE c.organization_id = $1 "
                      "AND ($2 = '' OR c.status = $2) ";
    drogon::orm::Result rows =
        privileged
            ? Database::client().execSqlSync(
                  sql + "ORDER BY c.created_at DESC LIMIT $3::int OFFSET $4::int",
                  context.member.organizationId,
                  status,
                  limit,
                  offset)
            : Database::client().execSqlSync(
                  sql +
                      "AND c.member_id = $3 "
                      "ORDER BY c.created_at DESC LIMIT $4::int OFFSET $5::int",
                  context.member.organizationId,
                  status,
                  context.member.id,
                  limit,
                  offset);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(claimJson(row));
    Json::Value result;
    result["items"] = items;
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value AiSubsidyService::claim(const AuthContext& context,
                                    const std::string& claimId)
{
    if (!looksLikeId(claimId))
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row row = loadClaim(transaction,
                                      context.member.organizationId,
                                      claimId,
                                      false);
            if (!reviewer(context) &&
                row["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "You may not view this claim");
            Json::Value result;
            result["claim"] = claimJson(row);
            result["calculation"] =
                calculateClaim(transaction, context.member.organizationId, claimId);
            return result;
        });
}

Json::Value AiSubsidyService::createClaim(const AuthContext& context,
                                          const std::string& idempotencyKey,
                                          const Json::Value& body)
{
    const std::string bountyId = web::requireString(body, "bounty_id", 64);
    const std::string submissionId =
        web::requireString(body, "submission_id", 64);
    const std::string modelId = web::requireString(body, "model_id", 64);
    const std::string comparatorId =
        web::optionalString(body, "comparator_model_id");
    const std::string periodStart =
        web::requireString(body, "period_start", 20);
    const std::string periodEnd = web::requireString(body, "period_end", 20);
    const std::string evidence = web::optionalString(body, "evidence");
    const std::string explanation = web::optionalString(body, "explanation");
    if (evidence.size() > 20000 || explanation.size() > 4000)
        throw web::ApiError(400, "INVALID_FIELD", "Claim text is too long");

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "ai_claim",
                idempotencyKey);
            if (existing)
                return claimDetail(transaction, context, *existing);

            auto submission = transaction.execSqlSync(
                "SELECT s.member_id::text AS member_id, "
                "s.bounty_id::text AS bounty_id, b.reward_max, "
                "b.reward_min, b.status AS bounty_status, "
                "(SELECT amount FROM reward_grants rg "
                " WHERE rg.submission_id = s.id "
                " AND rg.member_id = s.member_id) AS grant_amount "
                "FROM submissions s JOIN bounties b ON b.id = s.bounty_id "
                "WHERE s.id = $1 AND s.organization_id = $2 "
                "AND s.member_id = $3",
                submissionId,
                context.member.organizationId,
                context.member.id);
            if (submission.empty())
                throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                    "Submission not found");
            if (submission[0]["bounty_id"].as<std::string>() != bountyId)
                throw web::ApiError(422, "INVALID_FIELD",
                                    "Submission belongs to another bounty");
            if (submission[0]["bounty_status"].as<std::string>() != "ACCEPTED")
                throw web::ApiError(422, "SUBMISSION_NOT_ACCEPTED",
                                    "AI subsidy requires an accepted submission");
            std::int64_t baseReward = 0;
            if (!submission[0]["grant_amount"].isNull())
                baseReward = submission[0]["grant_amount"].as<std::int64_t>();
            else
                baseReward =
                    web::optionalInt64(body, "base_reward", 0);
            if (baseReward <= 0)
                throw web::ApiError(400, "INVALID_FIELD",
                                    "base_reward is required before a reward grant exists");
            if (baseReward < submission[0]["reward_min"].as<std::int64_t>() ||
                baseReward > submission[0]["reward_max"].as<std::int64_t>())
                throw web::ApiError(422, "INVALID_FIELD",
                                    "base_reward is outside the bounty range");

            auto duplicate = transaction.execSqlSync(
                "SELECT 1 FROM ai_claims WHERE organization_id = $1 "
                "AND submission_id = $2 AND model_id = $3 "
                "AND period_start = $4::date AND period_end = $5::date "
                "AND status IN ('SUBMITTED','UNDER_REVIEW','APPROVED','SETTLED')",
                context.member.organizationId,
                submissionId,
                modelId,
                periodStart,
                periodEnd);
            if (!duplicate.empty())
                throw web::ApiError(409, "DUPLICATE_USAGE",
                                    "This usage period was already claimed");

            auto model = transaction.execSqlSync(
                "SELECT * FROM ai_models WHERE id = $1 AND active",
                modelId);
            if (model.empty())
                throw web::ApiError(404, "MODEL_NOT_FOUND",
                                    "AI model not found");
            if (!comparatorId.empty())
            {
                auto comparator = transaction.execSqlSync(
                    "SELECT 1 FROM ai_models WHERE id = $1 AND active",
                    comparatorId);
                if (comparator.empty())
                    throw web::ApiError(404, "MODEL_NOT_FOUND",
                                        "Comparator model not found");
            }
            const auto reference =
                referencePriceMicro(transaction, context.member.organizationId);
            const std::int64_t inputTokens =
                web::optionalInt64(body, "input_tokens", 0);
            const std::int64_t outputTokens =
                web::optionalInt64(body, "output_tokens", 0);
            const std::int64_t cachedTokens =
                web::optionalInt64(body, "cached_input_tokens", 0);
            const std::int64_t reasoningUnits =
                web::optionalInt64(body, "reasoning_units", 0);
            const std::int64_t toolUnits =
                web::optionalInt64(body, "tool_units", 0);
            if (inputTokens + outputTokens + cachedTokens + reasoningUnits +
                    toolUnits <=
                0)
                throw web::ApiError(400, "INVALID_FIELD",
                                    "At least one usage quantity is required");
            const int functionality =
                static_cast<int>(web::requireInt64(body, "functionality", 0));
            const int quality =
                static_cast<int>(web::requireInt64(body, "quality", 0));
            const int understanding =
                static_cast<int>(web::requireInt64(body, "understanding", 0));
            if (functionality > 35 || quality > 25 || understanding > 25)
                throw web::ApiError(400, "INVALID_FIELD",
                                    "Quality scores exceed the rubric maximum");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO ai_claims "
                "(organization_id, member_id, bounty_id, submission_id, "
                " model_id, comparator_model_id, period_start, period_end, "
                " input_tokens, output_tokens, cached_input_tokens, "
                " reasoning_units, tool_units, tool_cost_micro, discount_micro, "
                " evidence, explanation, functionality, quality, understanding, "
                " reference_usd_micro_per_dc, base_reward_minor) "
                "VALUES ($1, $2, $3, $4, $5, NULLIF($6, '')::uuid, "
                "        $7::date, $8::date, $9, $10, $11, $12, $13, $14, $15, "
                "        $16, $17, $18, $19, $20, $21, $22) RETURNING id::text",
                context.member.organizationId,
                context.member.id,
                bountyId,
                submissionId,
                modelId,
                comparatorId,
                periodStart,
                periodEnd,
                inputTokens,
                outputTokens,
                cachedTokens,
                reasoningUnits,
                toolUnits,
                web::optionalInt64(body, "tool_cost_micro", 0),
                web::optionalInt64(body, "discount_micro", 0),
                evidence,
                explanation,
                functionality,
                quality,
                understanding,
                reference,
                baseReward);
            if (inserted.empty())
                throw std::runtime_error("AI claim insert failed");
            const std::string claimId = inserted[0]["id"].as<std::string>();
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "ai_claim",
                                        idempotencyKey,
                                        claimId);
            Json::Value audit;
            audit["bounty_id"] = bountyId;
            audit["submission_id"] = submissionId;
            audit["model_id"] = modelId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "AI_CLAIM_SUBMITTED",
                                             "ai_claim",
                                             claimId,
                                             audit);
            return claimDetail(transaction, context, claimId);
        });
}

Json::Value AiSubsidyService::reviewClaim(const AuthContext& context,
                                          const std::string& claimId,
                                          const Json::Value& body)
{
    if (!looksLikeId(claimId))
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
    web::requireAnyRole(context, {"BOUNTY_REVIEWER", "ADMIN", "EVALUATOR"});
    const std::string action = web::requireString(body, "action", 20);
    if (action != "approve" && action != "reject")
        throw web::ApiError(400, "INVALID_FIELD",
                            "action must be approve or reject");
    const std::string note = web::optionalString(body, "note");
    if (action == "approve" && note.empty())
        throw web::ApiError(400, "INVALID_FIELD",
                            "A decision note is required for approval");
    const std::string envelopeId = web::optionalString(body, "envelope_id");
    if (action == "approve" && envelopeId.empty())
        throw web::ApiError(400, "INVALID_FIELD",
                            "An approved funding envelope is required");

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row row = loadClaim(transaction,
                                      context.member.organizationId,
                                      claimId,
                                      true);
            if (row["member_id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not review their own claim");
            if (row["status"].as<std::string>() != "SUBMITTED" &&
                row["status"].as<std::string>() != "UNDER_REVIEW")
                throw web::ApiError(409, "CLAIM_NOT_PENDING",
                                    "The claim is not awaiting review");
            if (!row["ledger_transaction_id"].isNull())
                throw web::ApiError(409,
                                    "CLAIM_ALREADY_SETTLED",
                                    "A settled claim cannot be reviewed again; "
                                    "open an appeal instead");

            const int functionality = body.isMember("functionality")
                                          ? static_cast<int>(web::requireInt64(
                                                body, "functionality", 0))
                                          : row["functionality"].as<int>();
            const int quality = body.isMember("quality")
                                    ? static_cast<int>(web::requireInt64(
                                          body, "quality", 0))
                                    : row["quality"].as<int>();
            const int understanding =
                body.isMember("understanding")
                    ? static_cast<int>(web::requireInt64(
                          body, "understanding", 0))
                    : row["understanding"].as<int>();
            if (functionality > 35 || quality > 25 || understanding > 25)
                throw web::ApiError(400, "INVALID_FIELD",
                                    "Quality scores exceed the rubric maximum");

            const std::string comparatorId =
                body.isMember("comparator_model_id")
                    ? web::optionalString(body, "comparator_model_id")
                    : (row["comparator_model_id"].isNull()
                           ? ""
                           : row["comparator_model_id"].as<std::string>());
            if (!comparatorId.empty())
            {
                auto comparator = transaction.execSqlSync(
                    "SELECT 1 FROM ai_models WHERE id = $1 AND active",
                    comparatorId);
                if (comparator.empty())
                    throw web::ApiError(404, "MODEL_NOT_FOUND",
                                        "Comparator model not found");
            }
            transaction.execSqlSync(
                "UPDATE ai_claims SET functionality = $3, quality = $4, "
                "understanding = $5, comparator_model_id = "
                "NULLIF($6, '')::uuid, status = 'UNDER_REVIEW', "
                "reviewer_member_id = $7 WHERE id = $1 AND organization_id = $2",
                claimId,
                context.member.organizationId,
                functionality,
                quality,
                understanding,
                comparatorId,
                context.member.id);

            Json::Value calculation =
                calculateClaim(transaction, context.member.organizationId, claimId);
            const auto subsidy = calculation["subsidy"].as<std::int64_t>();
            const double normalizedQuality =
                calculation["quality_score"].asDouble();

            if (action == "reject")
            {
                transaction.execSqlSync(
                    "UPDATE ai_claims SET status = 'REJECTED', "
                    "decision_note = $3, reviewer_member_id = $4, "
                    "decided_at = now() WHERE id = $1 AND organization_id = $2",
                    claimId,
                    context.member.organizationId,
                    note,
                    context.member.id);
                Json::Value audit;
                audit["decision"] = "REJECTED";
                audit["note"] = note;
                infrastructure::appendAuditEvent(transaction,
                                                 context.member.organizationId,
                                                 context.member.id,
                                                 "AI_CLAIM_REVIEWED",
                                                 "ai_claim",
                                                 claimId,
                                                 audit);
                NotificationService::notify(
                    transaction,
                    context.member.organizationId,
                    row["member_id"].as<std::string>(),
                    "AI_CLAIM",
                    "AI subsidy claim rejected",
                    note,
                    "ai_claim",
                    claimId);
                Json::Value result;
                result["claim"] = claimJson(loadClaim(
                    transaction, context.member.organizationId, claimId, false));
                return result;
            }

            if (normalizedQuality < 70.0)
                throw web::ApiError(422, "QUALITY_TOO_LOW",
                                    "Normalized core quality is below 70");
            if (understanding < 15)
                throw web::ApiError(422, "UNDERSTANDING_TOO_LOW",
                                    "Demonstrated understanding must be at least 15/25");
            if (subsidy <= 0)
                throw web::ApiError(422, "NO_ELIGIBLE_SUBSIDY",
                                    "The claim produces no eligible subsidy");

            auto envelope = transaction.execSqlSync(
                "SELECT id::text AS id, amount, envelope_consumed "
                "FROM monetary_proposals WHERE id = $1 AND organization_id = $2 "
                "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' "
                "AND amount IS NOT NULL FOR UPDATE",
                envelopeId,
                context.member.organizationId);
            if (envelope.empty())
                throw web::ApiError(409, "ENVELOPE_NOT_AVAILABLE",
                                    "The funding envelope is not approved");
            if (envelope[0]["amount"].as<std::int64_t>() -
                    envelope[0]["envelope_consumed"].as<std::int64_t>() <
                subsidy)
                throw web::ApiError(409, "INSUFFICIENT_ENVELOPE",
                                    "The funding envelope has insufficient room");

            auto aggregate = transaction.execSqlSync(
                "SELECT COALESCE(SUM(subsidy_minor), 0) AS used "
                "FROM ai_claims WHERE organization_id = $1 AND bounty_id = $2 "
                "AND id <> $3 AND status IN ('APPROVED', 'SETTLED')",
                context.member.organizationId,
                row["bounty_id"].as<std::string>(),
                claimId);
            auto bounty = transaction.execSqlSync(
                "SELECT reward_max FROM bounties WHERE id = $1 AND organization_id = $2",
                row["bounty_id"].as<std::string>(),
                context.member.organizationId);
            if (bounty.empty())
                throw web::ApiError(404, "BOUNTY_NOT_FOUND", "Bounty not found");
            const auto used =
                aggregate.empty() ? 0 : aggregate[0]["used"].as<std::int64_t>();
            const auto cap =
                static_cast<std::int64_t>(
                    std::floor(static_cast<double>(
                                   bounty[0]["reward_max"].as<std::int64_t>()) *
                               0.20));
            if (used + subsidy > cap)
                throw web::ApiError(409, "TEAM_SUBSIDY_CAP",
                                    "The combined team subsidy would exceed 20% of the bounty");

            const std::string issuanceWallet = systemWalletId(
                transaction, context.member.organizationId, "ISSUANCE_CONTROL");
            const std::string memberWallet = memberWalletId(
                transaction, context.member.organizationId,
                row["member_id"].as<std::string>());
            const std::string ledgerTransactionId = postLedgerTransaction(
                transaction,
                {context.member.organizationId,
                 "ISSUANCE",
                 "AI subsidy settlement",
                 "AI_CLAIM",
                 claimId,
                 context.member.id,
                 {{issuanceWallet, -subsidy}, {memberWallet, subsidy}}});
            std::int64_t xpEventId = 0;
            const auto xp = domain::aiSubsidyXp(subsidy);
            if (xp > 0)
            {
                XpService::appendEvent(transaction,
                                       context.member.organizationId,
                                       row["member_id"].as<std::string>(),
                                       xp,
                                       0,
                                       "AI_SUBSIDY",
                                       "AI subsidy XP",
                                       "AI_CLAIM",
                                       claimId,
                                       context.member.id,
                                       &xpEventId);
            }
            transaction.execSqlSync(
                "UPDATE monetary_proposals SET envelope_consumed = "
                "envelope_consumed + $3 WHERE id = $1 AND organization_id = $2",
                envelopeId,
                context.member.organizationId,
                subsidy);
            transaction.execSqlSync(
                "UPDATE ai_claims SET status = 'SETTLED', decision_note = $3, "
                "reviewer_member_id = $4, envelope_id = $5, "
                "ledger_transaction_id = $6, xp_event_id = NULLIF($7::bigint, 0), "
                "decided_at = now() WHERE id = $1 AND organization_id = $2",
                claimId,
                context.member.organizationId,
                note,
                context.member.id,
                envelopeId,
                ledgerTransactionId,
                xpEventId);
            Json::Value audit;
            audit["decision"] = "APPROVED";
            audit["subsidy"] = number(subsidy);
            audit["xp_awarded"] = number(xp);
            audit["envelope_id"] = envelopeId;
            audit["ledger_transaction_id"] = ledgerTransactionId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "AI_CLAIM_REVIEWED",
                                             "ai_claim",
                                             claimId,
                                             audit);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                row["member_id"].as<std::string>(),
                "AI_CLAIM",
                "AI subsidy approved",
                "Subsidy: " + std::to_string(subsidy / 100) +
                    " DC, XP: " + std::to_string(xp) + ".",
                "ai_claim",
                claimId);
            Json::Value result;
            result["claim"] = claimJson(loadClaim(
                transaction, context.member.organizationId, claimId, false));
            result["settlement"] = calculation;
            result["ledger_transaction_id"] = ledgerTransactionId;
            result["xp_awarded"] = number(xp);
            return result;
        });
}

Json::Value AiSubsidyService::cancelClaim(const AuthContext& context,
                                          const std::string& claimId)
{
    if (!looksLikeId(claimId))
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT member_id::text AS member_id, status FROM ai_claims "
                "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                claimId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
            if (rows[0]["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the claimant may cancel this claim");
            if (rows[0]["status"].as<std::string>() != "SUBMITTED" &&
                rows[0]["status"].as<std::string>() != "UNDER_REVIEW")
                throw web::ApiError(409, "CLAIM_NOT_CANCELLABLE",
                                    "The claim can no longer be cancelled");
            transaction.execSqlSync(
                "UPDATE ai_claims SET status = 'CANCELLED', "
                "decided_at = now() WHERE id = $1",
                claimId);
            Json::Value result;
            result["claim"] = claimJson(loadClaim(
                transaction, context.member.organizationId, claimId, false));
            return result;
        });
}

namespace
{

Json::Value appealJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["claim_id"] = row["claim_id"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["bounty_title"] = row["bounty_title"].as<std::string>();
    item["model_name"] = row["model_name"].as<std::string>();
    item["reason"] = row["reason"].as<std::string>();
    item["evidence"] = row["evidence"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["adjustment_minor"] =
        number(row["adjustment_minor"].as<std::int64_t>());
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = row["decided_at"].isNull()
                             ? Json::Value::null
                             : Json::Value(row["decided_at"].as<std::string>());
    return item;
}

}  // namespace

Json::Value AiSubsidyService::appeals(const AuthContext& context,
                                      bool mineOnly,
                                      int limit)
{
    const bool privileged = reviewer(context);
    auto rows = Database::client().execSqlSync(
        "SELECT a.id::text AS id, a.claim_id::text AS claim_id, "
        "a.member_id::text AS member_id, m.username, b.title AS bounty_title, "
        "model.model_name, a.reason, a.evidence, a.status, a.decision_note, "
        "a.adjustment_minor, a.created_at::text AS created_at, "
        "a.decided_at::text AS decided_at "
        "FROM ai_claim_appeals a "
        "JOIN ai_claims c ON c.id = a.claim_id "
        "JOIN bounties b ON b.id = c.bounty_id "
        "JOIN ai_models model ON model.id = c.model_id "
        "JOIN members m ON m.id = a.member_id "
        "WHERE a.organization_id = $1 AND (NOT $2::bool OR a.member_id = $3) "
        "ORDER BY a.created_at DESC LIMIT $4::int",
        context.member.organizationId,
        mineOnly || !privileged,
        context.member.id,
        std::max(1, std::min(limit, 200)));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(appealJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_review"] = privileged;
    return result;
}

Json::Value AiSubsidyService::createAppeal(const AuthContext& context,
                                           const std::string& claimId,
                                           const Json::Value& body)
{
    if (!looksLikeId(claimId))
        throw web::ApiError(404, "CLAIM_NOT_FOUND", "AI claim not found");
    const std::string reason = web::requireString(body, "reason", 5000);
    if (reason.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The appeal reason must be at least 20 characters");
    const std::string evidence = web::optionalString(body, "evidence", "");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row claim = loadClaim(transaction,
                                        context.member.organizationId,
                                        claimId,
                                        true);
            if (claim["member_id"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the claimant may appeal");
            const std::string status = claim["status"].as<std::string>();
            if (status != "SETTLED" && status != "REJECTED")
                throw web::ApiError(409, "CLAIM_NOT_DECIDED",
                                    "Only a decided claim can be appealed");
            auto existing = transaction.execSqlSync(
                "SELECT 1 FROM ai_claim_appeals WHERE organization_id = $1 "
                "AND claim_id = $2 AND member_id = $3 AND status = 'OPEN'",
                context.member.organizationId,
                claimId,
                context.member.id);
            if (!existing.empty())
                throw web::ApiError(409, "APPEAL_ALREADY_OPEN",
                                    "An appeal is already open for this claim");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO ai_claim_appeals "
                "(organization_id, claim_id, member_id, reason, evidence) "
                "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id, "
                "created_at::text AS created_at",
                context.member.organizationId,
                claimId,
                context.member.id,
                reason,
                evidence);
            if (inserted.empty())
                throw std::runtime_error("appeal insert failed");
            Json::Value payload;
            payload["appeal_id"] = inserted[0]["id"].as<std::string>();
            payload["claim_id"] = claimId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "AI_APPEAL_OPENED",
                                             "ai_appeal",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            Json::Value result;
            result["id"] = inserted[0]["id"].as<std::string>();
            result["claim_id"] = claimId;
            result["status"] = "OPEN";
            result["created_at"] = inserted[0]["created_at"].as<std::string>();
            return result;
        });
}

Json::Value AiSubsidyService::decideAppeal(const AuthContext& context,
                                           const std::string& appealId,
                                           const Json::Value& body)
{
    if (!looksLikeId(appealId))
        throw web::ApiError(404, "APPEAL_NOT_FOUND", "Appeal not found");
    if (!reviewer(context))
        throw web::ApiError(403, "FORBIDDEN", "A reviewer role is required");
    const std::string decision =
        upperCopy(web::requireString(body, "decision", 20));
    if (decision != "UPHELD" && decision != "OVERTURNED" &&
        decision != "DISMISSED")
        throw web::ApiError(400, "INVALID_FIELD", "invalid appeal decision");
    const std::string note = web::requireString(body, "note", 5000);
    const std::int64_t adjustment =
        web::optionalInt64(body, "adjustment_minor", 0);
    if (adjustment != 0 && decision != "OVERTURNED")
        throw web::ApiError(422, "INVALID_FIELD",
                            "Only an overturned appeal may adjust DC");
    if (adjustment > 0)
    {
        // The positive adjustment uses an approved envelope.
        const std::string envelopeId =
            web::optionalString(body, "envelope_id");
        if (envelopeId.empty())
            throw web::ApiError(422, "INVALID_FIELD",
                                "A positive adjustment requires an envelope");
    }

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT a.id::text AS id, a.claim_id::text AS claim_id, "
                "a.member_id::text AS member_id, a.status, "
                "c.reviewer_member_id::text AS claim_reviewer "
                "FROM ai_claim_appeals a JOIN ai_claims c ON c.id = a.claim_id "
                "WHERE a.id = $1 AND a.organization_id = $2 FOR UPDATE OF a",
                appealId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "APPEAL_NOT_FOUND", "Appeal not found");
            const auto& row = rows[0];
            if (row["status"].as<std::string>() != "OPEN")
                throw web::ApiError(409, "APPEAL_NOT_OPEN",
                                    "This appeal has already been decided");
            if (row["member_id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not decide their own appeal");
            if (!row["claim_reviewer"].isNull() &&
                row["claim_reviewer"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "ORIGINAL_REVIEWER_FORBIDDEN",
                                    "The original claim reviewer may not decide the appeal");

            std::string adjustmentTransactionId;
            if (adjustment > 0)
            {
                const std::string envelopeId =
                    web::optionalString(body, "envelope_id");
                auto envelope = transaction.execSqlSync(
                    "SELECT id::text AS id, amount, envelope_consumed "
                    "FROM monetary_proposals WHERE id = $1 AND organization_id = $2 "
                    "AND kind = 'ISSUANCE_ENVELOPE' AND status = 'APPROVED' "
                    "FOR UPDATE",
                    envelopeId,
                    context.member.organizationId);
                if (envelope.empty())
                    throw web::ApiError(404, "ENVELOPE_NOT_FOUND",
                                        "Approved funding envelope not found");
                const auto remaining =
                    envelope[0]["amount"].as<std::int64_t>() -
                    envelope[0]["envelope_consumed"].as<std::int64_t>();
                if (remaining < adjustment)
                    throw web::ApiError(409, "INSUFFICIENT_ENVELOPE",
                                        "The envelope cannot fund this adjustment");
                const std::string issuanceWallet = systemWalletId(
                    transaction, context.member.organizationId, "ISSUANCE_CONTROL");
                const std::string memberWallet = memberWalletId(
                    transaction, context.member.organizationId,
                    row["member_id"].as<std::string>());
                LedgerTransactionSpec spec;
                spec.organizationId = context.member.organizationId;
                spec.kind = "ISSUANCE";
                spec.description = "AI subsidy appeal adjustment";
                spec.referenceType = "AI_APPEAL";
                spec.referenceId = appealId;
                spec.createdBy = context.member.id;
                spec.postings = {{issuanceWallet, -adjustment},
                                 {memberWallet, adjustment}};
                adjustmentTransactionId =
                    postLedgerTransaction(transaction, spec);
                transaction.execSqlSync(
                    "UPDATE monetary_proposals SET envelope_consumed = "
                    "envelope_consumed + $2::bigint WHERE id = $1",
                    envelopeId,
                    std::to_string(adjustment));
            }
            else if (adjustment < 0)
            {
                const std::int64_t amount = -adjustment;
                const std::string memberWallet = memberWalletId(
                    transaction, context.member.organizationId,
                    row["member_id"].as<std::string>());
                if (lockedWalletBalance(transaction,
                                        context.member.organizationId,
                                        memberWallet) < amount)
                    throw web::ApiError(409, "INSUFFICIENT_FUNDS",
                                        "The member cannot fund this clawback");
                const std::string issuanceWallet = systemWalletId(
                    transaction, context.member.organizationId, "ISSUANCE_CONTROL");
                LedgerTransactionSpec spec;
                spec.organizationId = context.member.organizationId;
                spec.kind = "ADJUSTMENT";
                spec.description = "AI subsidy appeal clawback";
                spec.referenceType = "AI_APPEAL";
                spec.referenceId = appealId;
                spec.createdBy = context.member.id;
                spec.postings = {{memberWallet, -amount},
                                 {issuanceWallet, amount}};
                adjustmentTransactionId =
                    postLedgerTransaction(transaction, spec);
            }

            transaction.execSqlSync(
                "UPDATE ai_claim_appeals SET status = $2, decision_note = $3, "
                "reviewer_member_id = $4, adjustment_minor = $5::bigint, "
                "adjustment_transaction_id = NULLIF($6, '')::uuid, "
                "decided_at = now() WHERE id = $1",
                appealId,
                decision,
                note,
                context.member.id,
                std::to_string(adjustment),
                adjustmentTransactionId);
            Json::Value payload;
            payload["appeal_id"] = appealId;
            payload["decision"] = decision;
            payload["adjustment_minor"] = number(adjustment);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "AI_APPEAL_DECIDED",
                                             "ai_appeal",
                                             appealId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                row["member_id"].as<std::string>(),
                "AI_SUBSIDY",
                "AI subsidy appeal decided",
                "The appeal was " + lowerCopy(decision) + ". " + note,
                "ai_appeal",
                appealId);
            Json::Value result;
            result["id"] = appealId;
            result["status"] = decision;
            result["adjustment_minor"] = number(adjustment);
            result["adjustment_transaction_id"] =
                adjustmentTransactionId.empty()
                    ? Json::Value::null
                    : Json::Value(adjustmentTransactionId);
            return result;
        });
}

}  // namespace dcms::application
