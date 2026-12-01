#include "domain/ledger/Ledger.h"

#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>

namespace dcms::domain {

bool isBalanced(const std::vector<LedgerPosting>& postings)
{
    std::int64_t total = 0;
    for (const auto& posting : postings)
    {
        if (posting.amount == 0)
            return false;
        if ((posting.amount > 0 &&
             total > std::numeric_limits<std::int64_t>::max() - posting.amount) ||
            (posting.amount < 0 &&
             total < std::numeric_limits<std::int64_t>::min() - posting.amount))
            return false;
        total += posting.amount;
    }
    return postings.size() >= 2 && total == 0;
}

void requireBalanced(const std::vector<LedgerPosting>& postings)
{
    if (postings.size() < 2)
        throw std::invalid_argument("a ledger transaction needs at least two postings");

    std::set<std::string> wallets;
    for (const auto& posting : postings)
    {
        if (posting.walletId.empty())
            throw std::invalid_argument("posting wallet id is empty");
        if (posting.amount == 0)
            throw std::invalid_argument("posting amount may not be zero");
        if (!wallets.insert(posting.walletId).second)
            throw std::invalid_argument("a wallet may appear only once per transaction");
    }
    if (!isBalanced(postings))
        throw std::invalid_argument("ledger postings do not balance to zero");
}

std::int64_t checkedAdd(std::int64_t left, std::int64_t right)
{
    if ((right > 0 && left > std::numeric_limits<std::int64_t>::max() - right) ||
        (right < 0 && left < std::numeric_limits<std::int64_t>::min() - right))
        throw std::overflow_error("monetary amount overflow");
    return left + right;
}

}  // namespace dcms::domain
