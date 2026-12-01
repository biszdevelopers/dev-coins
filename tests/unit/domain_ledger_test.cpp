#include <gtest/gtest.h>

#include "domain/ledger/Ledger.h"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using dcms::domain::LedgerPosting;

constexpr std::int64_t kInt64Max = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t kInt64Min = std::numeric_limits<std::int64_t>::min();

}  // namespace

TEST(LedgerBalanceTest, AcceptsTwoPostingsThatSumToZero)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 100},
        {"wallet-b", -100},
    };

    EXPECT_TRUE(dcms::domain::isBalanced(postings));
    EXPECT_NO_THROW(dcms::domain::requireBalanced(postings));
}

TEST(LedgerBalanceTest, AcceptsThreePostingsThatSumToZero)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 500},
        {"wallet-b", -200},
        {"wallet-c", -300},
    };

    EXPECT_TRUE(dcms::domain::isBalanced(postings));
    EXPECT_NO_THROW(dcms::domain::requireBalanced(postings));
}

TEST(LedgerBalanceTest, AcceptsExtremeValuesThatStillBalance)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", kInt64Max},
        {"wallet-b", -kInt64Max},
    };

    EXPECT_TRUE(dcms::domain::isBalanced(postings));
    EXPECT_NO_THROW(dcms::domain::requireBalanced(postings));
}

TEST(LedgerBalanceTest, RejectsEmptyJournal)
{
    const std::vector<LedgerPosting> postings;

    EXPECT_FALSE(dcms::domain::isBalanced(postings));
    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsSinglePosting)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 100},
    };

    EXPECT_FALSE(dcms::domain::isBalanced(postings));
    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsUnbalancedPostings)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 100},
        {"wallet-b", -99},
    };

    EXPECT_FALSE(dcms::domain::isBalanced(postings));
    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsZeroAmount)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 100},
        {"wallet-b", 0},
        {"wallet-c", -100},
    };

    EXPECT_FALSE(dcms::domain::isBalanced(postings));
    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsDuplicateWallet)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", 100},
        {"wallet-a", -50},
        {"wallet-b", -50},
    };

    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsEmptyWalletId)
{
    const std::vector<LedgerPosting> postings{
        {"", 100},
        {"wallet-b", -100},
    };

    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerBalanceTest, RejectsSumThatOverflowsInt64)
{
    const std::vector<LedgerPosting> postings{
        {"wallet-a", kInt64Max},
        {"wallet-b", 1},
    };

    EXPECT_FALSE(dcms::domain::isBalanced(postings));
    EXPECT_THROW(dcms::domain::requireBalanced(postings), std::invalid_argument);
}

TEST(LedgerCheckedAddTest, AddsPositiveAmounts)
{
    EXPECT_EQ(dcms::domain::checkedAdd(100, 250), 350);
}

TEST(LedgerCheckedAddTest, AddsNegativeAmounts)
{
    EXPECT_EQ(dcms::domain::checkedAdd(-100, -250), -350);
}

TEST(LedgerCheckedAddTest, HandlesOppositeSigns)
{
    EXPECT_EQ(dcms::domain::checkedAdd(kInt64Max, kInt64Min), -1);
    EXPECT_EQ(dcms::domain::checkedAdd(kInt64Min, kInt64Max), -1);
    EXPECT_EQ(dcms::domain::checkedAdd(-5, 3), -2);
}

TEST(LedgerCheckedAddTest, KeepsBoundaryValuesUnchanged)
{
    EXPECT_EQ(dcms::domain::checkedAdd(kInt64Max, 0), kInt64Max);
    EXPECT_EQ(dcms::domain::checkedAdd(kInt64Min, 0), kInt64Min);
}

TEST(LedgerCheckedAddTest, ThrowsOnPositiveOverflow)
{
    EXPECT_THROW(dcms::domain::checkedAdd(kInt64Max, 1), std::overflow_error);
}

TEST(LedgerCheckedAddTest, ThrowsOnNegativeOverflow)
{
    EXPECT_THROW(dcms::domain::checkedAdd(kInt64Min, -1), std::overflow_error);
}
