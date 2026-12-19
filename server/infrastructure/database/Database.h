#pragma once

#include <drogon/orm/DbClient.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

#include "infrastructure/configuration/Config.h"
#include "infrastructure/database/Db.h"

namespace dcms::infrastructure {

class Database
{
  public:
    static void initialize(const Config& config);
    static Db& client();
    static drogon::orm::DbClientPtr rawWriter();
    static Dialect dialect();
    static bool isSqlite();
    static void shutdown();
};

// Commits on success, rolls back on any exception, and rethrows.
//
// The transaction wrapper owns the real Drogon transaction. Releasing it
// starts the commit; we wait for the commit callback before the HTTP
// response is sent so callers never observe a "successful" response for an
// uncommitted transaction.
template <typename Function>
auto inTransaction(Function&& function)
{
    using ResultType = std::invoke_result_t<Function, Transaction&>;

    struct CommitState
    {
        std::mutex mutex;
        std::condition_variable condition;
        bool finished = false;
        bool succeeded = false;
    };
    auto state = std::make_shared<CommitState>();

    auto transaction = Database::client().newTransaction(
        [state](bool ok) {
            std::lock_guard<std::mutex> lock(state->mutex);
            state->finished = true;
            state->succeeded = ok;
            state->condition.notify_all();
        });

    auto waitForCommit = [&]() {
        std::unique_lock<std::mutex> lock(state->mutex);
        if (!state->condition.wait_for(lock,
                                       std::chrono::seconds(30),
                                       [&] { return state->finished; }))
            throw std::runtime_error("database commit timed out");
        if (!state->succeeded)
            throw std::runtime_error("database commit failed");
    };

    if constexpr (std::is_void_v<ResultType>)
    {
        try
        {
            function(*transaction);
        }
        catch (...)
        {
            transaction->rollback();
            throw;
        }

        transaction->commit();
        waitForCommit();
        return;
    }
    else
    {
        std::optional<ResultType> result;
        try
        {
            result.emplace(function(*transaction));
        }
        catch (...)
        {
            transaction->rollback();
            throw;
        }

        transaction->commit();
        waitForCommit();
        return std::move(*result);
    }
}

}  // namespace dcms::infrastructure
