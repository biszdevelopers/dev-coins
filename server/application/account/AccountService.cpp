#include "application/account/AccountService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <regex>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

const std::regex kUuidPattern(
    R"(^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$)");

bool looksLikeUuid(const std::string& value)
{
    return std::regex_match(value, kUuidPattern);
}

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool isPrivileged(const AuthContext& context)
{
    return context.member.hasRole("AUDITOR") ||
           context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("DMC_MEMBER") ||
           context.member.hasRole("ADMIN");
}

std::string transactionSelect()
{
    return std::string(
               "SELECT t.id::text AS id, t.kind, t.description, "
               "       t.reference_type, t.reference_id::text AS reference_id, ") +
           web::sqlUtc("t.created_at") +
           " AS created_at, t.simulated "
           "FROM ledger_transactions t ";
}

Json::Value transactionJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    if (row["reference_type"].isNull())
        item["reference_type"] = Json::Value::null;
    else
        item["reference_type"] = row["reference_type"].as<std::string>();
    if (row["reference_id"].isNull())
        item["reference_id"] = Json::Value::null;
    else
        item["reference_id"] = row["reference_id"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["simulated"] = row["simulated"].as<bool>();
    return item;
}

Json::Value transferResponse(drogon::orm::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& transactionId)
{
    auto rows = transaction.execSqlSync(
        "SELECT t.id::text AS id, e.amount AS amount, "
            "m.username AS username, " +
            web::sqlUtc("t.created_at") +
            " AS created_at "
            "FROM ledger_transactions t "
            "JOIN ledger_entries e ON e.transaction_id = t.id AND e.amount > 0 "
            "JOIN wallets w ON w.id = e.wallet_id "
            "JOIN members m ON m.id = w.owner_member_id "
            "WHERE t.id = $1 AND t.organization_id = $2",
        transactionId,
        organizationId);
    if (rows.empty())
        throw std::runtime_error("transfer transaction not found");

    Json::Value response;
    response["transaction_id"] = rows[0]["id"].as<std::string>();
    response["amount"] =
        static_cast<Json::Int64>(rows[0]["amount"].as<std::int64_t>());
    response["recipient_username"] = rows[0]["username"].as<std::string>();
    response["created_at"] = rows[0]["created_at"].as<std::string>();
    return response;
}

}  // namespace

Json::Value AccountService::listWallets(const AuthContext& context,
                                        const std::string& memberUsername)
{
    std::string targetMemberId = context.member.id;
    if (!memberUsername.empty() &&
        lowerCopy(memberUsername) != lowerCopy(context.member.username))
    {
        web::requireAnyRole(context,
                            {"AUDITOR", "EVALUATOR", "DMC_MEMBER", "ADMIN"});
        auto members = infrastructure::Database::client()->execSqlSync(
            "SELECT id::text FROM members "
            "WHERE organization_id = $1 AND lower(username) = lower($2) "
            "LIMIT 1",
            context.member.organizationId,
            memberUsername);
        if (members.empty())
            throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
        targetMemberId = members[0]["id"].as<std::string>();
    }

    auto rows = infrastructure::Database::client()->execSqlSync(
        "SELECT id::text AS id, kind, balance, currency FROM wallets "
        "WHERE organization_id = $1 AND owner_member_id = $2 "
        "  AND kind = 'MEMBER'",
        context.member.organizationId,
        targetMemberId);
    if (rows.empty())
        throw web::ApiError(404, "WALLET_NOT_FOUND", "Wallet not found");

    Json::Value item;
    item["id"] = rows[0]["id"].as<std::string>();
    item["kind"] = rows[0]["kind"].as<std::string>();
    item["balance"] =
        static_cast<Json::Int64>(rows[0]["balance"].as<std::int64_t>());
    item["currency"] = rows[0]["currency"].as<std::string>();

    const auto balance = rows[0]["balance"].as<std::int64_t>();

    Json::Value items(Json::arrayValue);
    items.append(item);

    Json::Value result;
    result["items"] = items;
    result["total"] = static_cast<Json::Int64>(balance);
    result["total_balance"] = static_cast<Json::Int64>(balance);
    return result;
}

Json::Value AccountService::listWalletTransactions(const AuthContext& context,
                                                   const std::string& walletId,
                                                   int limit,
                                                   int offset)
{
    if (!looksLikeUuid(walletId))
        throw web::ApiError(404, "WALLET_NOT_FOUND", "Wallet not found");

    auto wallet = infrastructure::Database::client()->execSqlSync(
        "SELECT owner_member_id::text AS owner_member_id FROM wallets "
        "WHERE id = $1 AND organization_id = $2",
        walletId,
        context.member.organizationId);
    if (wallet.empty())
        throw web::ApiError(404, "WALLET_NOT_FOUND", "Wallet not found");

    const bool owned = !wallet[0]["owner_member_id"].isNull() &&
                       wallet[0]["owner_member_id"].as<std::string>() ==
                           context.member.id;
    if (!owned && !isPrivileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "You may not view this wallet");

    auto transactions = infrastructure::Database::client()->execSqlSync(
        transactionSelect() +
            "WHERE t.organization_id = $1 "
            "AND EXISTS (SELECT 1 FROM ledger_entries e "
            "            WHERE e.transaction_id = t.id AND e.wallet_id = $2) "
            "ORDER BY t.created_at DESC, t.id DESC "
            "LIMIT $3::int OFFSET $4::int",
        context.member.organizationId,
        walletId,
        limit,
        offset);

    auto entries = infrastructure::Database::client()->execSqlSync(
        "SELECT e.transaction_id::text AS transaction_id, "
        "       e.wallet_id::text AS wallet_id, e.amount "
        "FROM ledger_entries e "
        "WHERE e.transaction_id IN ("
        "  SELECT t.id FROM ledger_transactions t "
        "  WHERE t.organization_id = $1 "
        "  AND EXISTS (SELECT 1 FROM ledger_entries x "
        "              WHERE x.transaction_id = t.id AND x.wallet_id = $2) "
        "  ORDER BY t.created_at DESC, t.id DESC LIMIT $3::int OFFSET $4::int) "
        "ORDER BY e.id",
        context.member.organizationId,
        walletId,
        limit,
        offset);

    std::map<std::string, Json::Value> entriesByTransaction;
    for (const auto& row : entries)
    {
        const std::string transactionId =
            row["transaction_id"].as<std::string>();
        auto& array = entriesByTransaction[transactionId];
        if (array.isNull())
            array = Json::Value(Json::arrayValue);
        Json::Value entry;
        entry["wallet_id"] = row["wallet_id"].as<std::string>();
        entry["amount"] =
            static_cast<Json::Int64>(row["amount"].as<std::int64_t>());
        array.append(entry);
    }

    Json::Value items(Json::arrayValue);
    for (const auto& row : transactions)
    {
        Json::Value item = transactionJson(row);
        const std::string transactionId = row["id"].as<std::string>();
        auto found = entriesByTransaction.find(transactionId);
        item["entries"] = found == entriesByTransaction.end()
                              ? Json::Value(Json::arrayValue)
                              : found->second;
        items.append(item);
    }

    Json::Value result;
    result["items"] = items;
    result["limit"] = static_cast<Json::Int64>(limit);
    result["offset"] = static_cast<Json::Int64>(offset);
    auto totals = infrastructure::Database::client()->execSqlSync(
        "SELECT COUNT(*) AS total FROM ledger_transactions t "
        "WHERE t.organization_id = $1 "
        "AND EXISTS (SELECT 1 FROM ledger_entries e "
        "            WHERE e.transaction_id = t.id AND e.wallet_id = $2)",
        context.member.organizationId,
        walletId);
    result["total"] = static_cast<Json::Int64>(
        totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    return result;
}

Json::Value AccountService::createTransfer(const AuthContext& context,
                                           const std::string& idempotencyKey,
                                           const std::string& recipientUsername,
                                           std::int64_t amount,
                                           const std::string& description)
{
    if (amount <= 0)
        throw web::ApiError(400, "INVALID_FIELD", "amount must be positive");
    if (description.size() > 500)
        throw web::ApiError(400, "INVALID_FIELD", "description is too long");

    return infrastructure::inTransaction(
        [&](drogon::orm::Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "transfer",
                idempotencyKey);
            if (existing)
                return transferResponse(transaction,
                                        context.member.organizationId,
                                        *existing);

            auto recipientRows = transaction.execSqlSync(
                "SELECT id::text AS id, username, status, is_system "
                "FROM members "
                "WHERE organization_id = $1 AND lower(username) = lower($2) "
                "LIMIT 1",
                context.member.organizationId,
                recipientUsername);
            if (recipientRows.empty())
                throw web::ApiError(404, "RECIPIENT_NOT_FOUND",
                                    "Recipient not found");

            const std::string recipientId =
                recipientRows[0]["id"].as<std::string>();
            const std::string canonicalUsername =
                recipientRows[0]["username"].as<std::string>();
            if (recipientId == context.member.id)
                throw web::ApiError(422, "INVALID_RECIPIENT",
                                    "You cannot transfer to yourself");
            if (recipientRows[0]["is_system"].as<bool>() ||
                recipientRows[0]["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(422, "INVALID_RECIPIENT",
                                    "The recipient is not eligible");

            const std::string senderWallet = memberWalletId(
                transaction,
                context.member.organizationId,
                context.member.id);
            const std::string recipientWallet = memberWalletId(
                transaction,
                context.member.organizationId,
                recipientId);

            const std::string transactionId = postLedgerTransaction(
                transaction,
                {context.member.organizationId,
                 "TRANSFER",
                 description.empty()
                     ? "Transfer to " + canonicalUsername
                     : description,
                 "member",
                 recipientId,
                 context.member.id,
                 {{senderWallet, -amount}, {recipientWallet, amount}}});

            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "transfer",
                                        idempotencyKey,
                                        transactionId);

            Json::Value payload;
            payload["sender"] = context.member.username;
            payload["recipient"] = canonicalUsername;
            payload["amount"] = static_cast<Json::Int64>(amount);
            payload["transaction_id"] = transactionId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "TRANSFER_COMPLETED",
                                             "ledger_transaction",
                                             transactionId,
                                             payload);

            return transferResponse(transaction,
                                    context.member.organizationId,
                                    transactionId);
        });
}

Json::Value AccountService::getTransaction(const AuthContext& context,
                                           const std::string& transactionId)
{
    if (!looksLikeUuid(transactionId))
        throw web::ApiError(404, "TRANSACTION_NOT_FOUND",
                            "Transaction not found");

    auto transactions = infrastructure::Database::client()->execSqlSync(
        transactionSelect() +
            "WHERE t.id = $1 AND t.organization_id = $2",
        transactionId,
        context.member.organizationId);
    if (transactions.empty())
        throw web::ApiError(404, "TRANSACTION_NOT_FOUND",
                            "Transaction not found");

    auto entries = infrastructure::Database::client()->execSqlSync(
        "SELECT e.wallet_id::text AS wallet_id, e.amount, "
        "       w.owner_member_id::text AS owner_member_id "
        "FROM ledger_entries e "
        "JOIN wallets w ON w.id = e.wallet_id "
        "WHERE e.transaction_id = $1 AND w.organization_id = $2 "
        "ORDER BY e.id",
        transactionId,
        context.member.organizationId);

    bool party = false;
    Json::Value entryItems(Json::arrayValue);
    for (const auto& row : entries)
    {
        if (!row["owner_member_id"].isNull() &&
            row["owner_member_id"].as<std::string>() == context.member.id)
            party = true;
        Json::Value entry;
        entry["wallet_id"] = row["wallet_id"].as<std::string>();
        entry["amount"] =
            static_cast<Json::Int64>(row["amount"].as<std::int64_t>());
        entryItems.append(entry);
    }
    if (!party && !isPrivileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "You are not a party to this transaction");

    Json::Value item = transactionJson(transactions[0]);
    item["entries"] = entryItems;
    return item;
}

}  // namespace dcms::application
