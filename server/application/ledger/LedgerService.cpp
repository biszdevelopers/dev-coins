#include "application/ledger/LedgerService.h"
#include "infrastructure/database/Db.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/LedgerServiceRepository.h"

namespace dcms::application {
namespace {

const std::set<std::string> kLedgerKinds = {
    "TRANSFER",       "ISSUANCE",        "RETIREMENT",     "REWARD",
    "ASSET_ACQUISITION", "TRADE",        "AUCTION_SETTLEMENT",
    "AUCTION_REFUND", "ESCROW_HOLD",     "ESCROW_RELEASE", "REFUND",
    "ADJUSTMENT"};

struct WalletState
{
    std::string id;
    std::string kind;
    std::int64_t balance{0};
};

std::string requireId(const dcms::infrastructure::Rows& result,
                      const std::string& message)
{
    if (result.empty())
        throw std::runtime_error(message);
    return result[0][0].as<std::string>();
}

}  // namespace

std::string postLedgerTransaction(infrastructure::Transaction& transaction,
                                  const LedgerTransactionSpec& spec)
{
    if (kLedgerKinds.find(spec.kind) == kLedgerKinds.end())
        throw std::invalid_argument("unknown ledger transaction kind: " +
                                    spec.kind);
    domain::requireBalanced(spec.postings);

    std::vector<domain::LedgerPosting> sorted = spec.postings;
    std::sort(sorted.begin(),
              sorted.end(),
              [](const auto& left, const auto& right) {
                  return left.walletId < right.walletId;
              });

    std::map<std::string, WalletState> wallets;
    for (const auto& posting : sorted)
    {
        auto rows = infrastructure::repositories::LedgerServiceRepository::selectWallets(transaction, posting.walletId, spec.organizationId);
        if (rows.empty())
            throw std::runtime_error("wallet not found in organisation");
        WalletState state;
        state.id = rows[0]["id"].as<std::string>();
        state.kind = rows[0]["kind"].as<std::string>();
        state.balance = rows[0]["balance"].as<std::int64_t>();
        wallets[state.id] = state;
    }

    for (const auto& posting : spec.postings)
    {
        if (posting.amount >= 0)
            continue;
        auto& wallet = wallets[posting.walletId];
        if (wallet.kind == "ISSUANCE_CONTROL" ||
            wallet.kind == "RETIREMENT_CONTROL")
            continue;
        if (wallet.balance + posting.amount < 0)
            throw web::ApiError(422, "INSUFFICIENT_FUNDS",
                                "A wallet has insufficient funds");
    }

    auto orgRows = infrastructure::repositories::LedgerServiceRepository::selectOrganizations(transaction, spec.organizationId);
    if (orgRows.empty())
        throw std::runtime_error("organisation not found");
    const bool simulated =
        orgRows[0]["deployment_profile"].as<std::string>() ==
        "GAME_SIMULATION";

    auto inserted = infrastructure::repositories::LedgerServiceRepository::insertLedgerTransactions(transaction, spec.organizationId, spec.kind, spec.description, spec.referenceType, spec.referenceId, spec.createdBy, simulated);
    if (inserted.empty())
        throw std::runtime_error("ledger transaction insert failed");
    const std::string transactionId = inserted[0]["id"].as<std::string>();

    for (const auto& posting : spec.postings)
    {
        infrastructure::repositories::LedgerServiceRepository::insertLedgerEntries(transaction, transactionId, posting.walletId, posting.amount);
    }

    // SQLite has no deferred constraint triggers. Assert the double-entry
    // invariant inside the same transaction on both engines.
    auto balance = infrastructure::repositories::LedgerServiceRepository::selectLedgerEntries(transaction, transactionId);
    if (balance.empty() || balance[0]["entries"].as<int>() < 2 ||
        balance[0]["total"].as<std::int64_t>() != 0)
        throw std::runtime_error("ledger transaction is unbalanced");
    return transactionId;
}

std::string memberWalletId(infrastructure::Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& memberId)
{
    auto rows = infrastructure::repositories::LedgerServiceRepository::selectWallets2(transaction, organizationId, memberId);
    if (rows.empty())
        throw std::runtime_error("member wallet not found");
    return rows[0]["id"].as<std::string>();
}

std::string systemWalletId(infrastructure::Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& kind)
{
    auto rows = infrastructure::repositories::LedgerServiceRepository::selectWallets3(transaction, organizationId, kind);
    if (rows.empty())
        throw std::runtime_error("system wallet not found: " + kind);
    return rows[0]["id"].as<std::string>();
}

std::int64_t lockedWalletBalance(infrastructure::Transaction& transaction,
                                 const std::string& organizationId,
                                 const std::string& walletId)
{
    auto rows = infrastructure::repositories::LedgerServiceRepository::selectWallets4(transaction, walletId, organizationId);
    if (rows.empty())
        throw std::runtime_error("wallet not found");
    return rows[0]["balance"].as<std::int64_t>();
}

std::optional<std::string> beginIdempotentOperation(
    infrastructure::Transaction& transaction,
    const std::string& organizationId,
    const std::string& memberId,
    const std::string& scope,
    const std::string& key)
{
    auto inserted = infrastructure::repositories::LedgerServiceRepository::insertIdempotencyKeys(transaction, organizationId, memberId, scope, key);
    if (!inserted.empty())
        return std::nullopt;

    auto existing = infrastructure::repositories::LedgerServiceRepository::selectIdempotencyKeys(transaction, organizationId, memberId, scope, key);
    if (existing.empty())
        throw std::runtime_error("idempotency reservation disappeared");
    if (existing[0]["resource_id"].isNull())
        throw web::ApiError(409, "IDEMPOTENCY_IN_PROGRESS",
                            "A request with this key is still being processed");
    return existing[0]["resource_id"].as<std::string>();
}

void completeIdempotentOperation(infrastructure::Transaction& transaction,
                                 const std::string& organizationId,
                                 const std::string& memberId,
                                 const std::string& scope,
                                 const std::string& key,
                                 const std::string& resourceId)
{
    auto updated = infrastructure::repositories::LedgerServiceRepository::updateIdempotencyKeys(transaction, organizationId, memberId, scope, key, resourceId);
    if (updated.empty())
        throw std::runtime_error("idempotency key was not reserved");
}

}  // namespace dcms::application
