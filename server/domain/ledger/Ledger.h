#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dcms::domain {

struct LedgerPosting
{
    std::string walletId;
    std::int64_t amount{0};
};

bool isBalanced(const std::vector<LedgerPosting>& postings);

// Throws std::invalid_argument when the journal is unbalanced, incomplete or
// contains duplicate wallets.
void requireBalanced(const std::vector<LedgerPosting>& postings);

std::int64_t checkedAdd(std::int64_t left, std::int64_t right);

}  // namespace dcms::domain
