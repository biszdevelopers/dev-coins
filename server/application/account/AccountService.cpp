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
#include "infrastructure/database/repositories/AccountServiceRepository.h"

namespace dcms::application {
namespace {

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");

bool looksLikeId(const std::string& value)
{
    return std::regex_match(value, kIdPattern);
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


Json::Value transactionJson(const dcms::infrastructure::Row& row)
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

Json::Value transferResponse(infrastructure::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& transactionId)
{
    auto rows = infrastructure::repositories::AccountServiceRepository::selectLedgerTransactions(transaction, transactionId, organizationId);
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
        auto members = infrastructure::repositories::AccountServiceRepository::selectMembers(infrastructure::Database::client(), context.member.organizationId, memberUsername);
        if (members.empty())
            throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
        targetMemberId = members[0]["id"].as<std::string>();
    }

    auto rows = infrastructure::repositories::AccountServiceRepository::selectWallets(infrastructure::Database::client(), context.member.organizationId, targetMemberId);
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
    if (!looksLikeId(walletId))
        throw web::ApiError(404, "WALLET_NOT_FOUND", "Wallet not found");

    auto wallet = infrastructure::repositories::AccountServiceRepository::selectWallets2(infrastructure::Database::client(), walletId, context.member.organizationId);
    if (wallet.empty())
        throw web::ApiError(404, "WALLET_NOT_FOUND", "Wallet not found");

    const bool owned = !wallet[0]["owner_member_id"].isNull() &&
                       wallet[0]["owner_member_id"].as<std::string>() ==
                           context.member.id;
    if (!owned && !isPrivileged(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "You may not view this wallet");

    auto transactions = infrastructure::repositories::AccountServiceRepository::query5(infrastructure::Database::client(), context.member.organizationId, walletId, limit, offset);

    auto entries = infrastructure::repositories::AccountServiceRepository::selectLedgerEntries(infrastructure::Database::client(), context.member.organizationId, walletId, limit, offset);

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
    auto totals = infrastructure::repositories::AccountServiceRepository::selectLedgerTransactions2(infrastructure::Database::client(), context.member.organizationId, walletId);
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
        [&](infrastructure::Transaction& transaction) -> Json::Value {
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

            auto recipientRows = infrastructure::repositories::AccountServiceRepository::selectMembers2(transaction, context.member.organizationId, recipientUsername);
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
    if (!looksLikeId(transactionId))
        throw web::ApiError(404, "TRANSACTION_NOT_FOUND",
                            "Transaction not found");

    auto transactions = infrastructure::repositories::AccountServiceRepository::query9(infrastructure::Database::client(), transactionId, context.member.organizationId);
    if (transactions.empty())
        throw web::ApiError(404, "TRANSACTION_NOT_FOUND",
                            "Transaction not found");

    auto entries = infrastructure::repositories::AccountServiceRepository::selectLedgerEntries2(infrastructure::Database::client(), transactionId, context.member.organizationId);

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
