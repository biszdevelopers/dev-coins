#pragma once

#include <json/json.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "domain/ledger/Ledger.h"

namespace drogon::orm {
class Transaction;
}

namespace dcms::application {

struct LedgerTransactionSpec
{
    std::string organizationId;
    std::string kind;
    std::string description;
    std::string referenceType;
    std::string referenceId;
    std::string createdBy;
    std::vector<domain::LedgerPosting> postings;
};

// Locks the affected wallets in deterministic order, checks organisation
// ownership and non-negative member balances, then inserts the journal.
// The caller must already be inside a database transaction.
std::string postLedgerTransaction(drogon::orm::Transaction& transaction,
                                  const LedgerTransactionSpec& spec);

std::string memberWalletId(drogon::orm::Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& memberId);

std::string systemWalletId(drogon::orm::Transaction& transaction,
                           const std::string& organizationId,
                           const std::string& kind);

std::int64_t lockedWalletBalance(drogon::orm::Transaction& transaction,
                                 const std::string& organizationId,
                                 const std::string& walletId);

// Idempotency reservation. Returns an existing resource id when the key was
// already used, or nullopt after reserving a new key. Throws a 409 ApiError
// when a concurrent request with the same key is still in flight.
std::optional<std::string> beginIdempotentOperation(
    drogon::orm::Transaction& transaction,
    const std::string& organizationId,
    const std::string& memberId,
    const std::string& scope,
    const std::string& key);

void completeIdempotentOperation(drogon::orm::Transaction& transaction,
                                 const std::string& organizationId,
                                 const std::string& memberId,
                                 const std::string& scope,
                                 const std::string& key,
                                 const std::string& resourceId);

}  // namespace dcms::application
