#pragma once

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Result.h>
#include <drogon/orm/SqlBinder.h>
#include <trantor/utils/Logger.h>

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "infrastructure/database/Dialect.h"
#include "infrastructure/database/Rows.h"

namespace dcms::infrastructure {

namespace detail {

template <typename Tuple, std::size_t Index = 0>
void bindNth(drogon::orm::internal::SqlBinder& binder,
             std::size_t position,
             const Tuple& values)
{
    if constexpr (Index < std::tuple_size_v<Tuple>)
    {
        if (position == Index)
        {
            binder << std::get<Index>(values);
            return;
        }
        bindNth<Tuple, Index + 1>(binder, position, values);
    }
    else
    {
        throw std::runtime_error(
            "SQL binds a placeholder with no matching argument");
    }
}

inline bool isReadStatement(const std::string& sql)
{
    std::size_t index = 0;
    while (index < sql.size() &&
           (sql[index] == ' ' || sql[index] == '\n' || sql[index] == '\t' ||
            sql[index] == '\r' || sql[index] == '('))
        ++index;
    std::string word;
    while (index < sql.size() &&
           std::isalpha(static_cast<unsigned char>(sql[index])))
    {
        word.push_back(static_cast<char>(
            std::toupper(static_cast<unsigned char>(sql[index]))));
        ++index;
    }
    return word == "SELECT" || word == "WITH" || word == "PRAGMA" ||
           word == "EXPLAIN";
}

}  // namespace detail

class Transaction;

// One API over PostgreSQL and SQLite. Statements are written with PostgreSQL
// syntax; SQLite mode translates them and binds parameters by their original
// `$n` number.
class Db
{
  public:
    Db() = default;
    Db(drogon::orm::DbClient* writer, drogon::orm::DbClient* reader,
       Dialect dialect, bool inTransaction = false);

    template <typename... Arguments>
    drogon::orm::Result execSqlSync(const std::string& sql,
                                    Arguments&&...args) const
    {
        drogon::orm::DbClient* client = activeClient(sql);
        if (client == nullptr)
            throw std::runtime_error("database is not initialized");
        const TranslatedSql& translated =
            translateSqlCached(sql, dialect_);
        if (dialect_ == Dialect::Postgres)
        {
            try
            {
                return client->execSqlSync(translated.text,
                                          std::forward<Arguments>(args)...);
            }
            catch (const std::exception& error)
            {
                LOG_ERROR << "postgresql statement failed: " << translated.text
                          << " :: " << error.what();
                throw;
            }
        }

        if constexpr (sizeof...(Arguments) == 0)
        {
            if (!translated.parameterOrder.empty())
                throw std::runtime_error(
                    "SQL expects parameters but none were provided: " + sql);
            try
            {
                return client->execSqlSync(translated.text);
            }
            catch (const std::exception& error)
            {
                LOG_ERROR << "sqlite statement failed: " << translated.text
                          << " :: " << error.what();
                throw;
            }
        }
        else
        {
            std::size_t maximum = 0;
            for (const std::size_t number : translated.parameterOrder)
                maximum = number > maximum ? number : maximum;
            if (maximum > sizeof...(Arguments))
                throw std::runtime_error(
                    "SQL expects more parameters (" + std::to_string(maximum) +
                    ") than were provided: " + sql);

            drogon::orm::Result result(nullptr);
            {
                auto binder = *client << translated.text;
                auto values = std::forward_as_tuple(args...);
                for (const std::size_t number : translated.parameterOrder)
                    detail::bindNth(binder, number - 1, values);
                binder << drogon::orm::Mode::Blocking;
                binder >> [&result](const drogon::orm::Result& rows) {
                    result = rows;
                };
                try
                {
                    binder.exec();
                }
                catch (const std::exception& error)
                {
                    LOG_ERROR << "sqlite statement failed: " << translated.text
                              << " :: " << error.what();
                    throw;
                }
            }
            return result;
        }
    }

    std::shared_ptr<Transaction> newTransaction(
        const std::function<void(bool)>& commitCallback = {}) const;

    drogon::orm::DbClient& rawWriter() const;
    Dialect dialect() const noexcept { return dialect_; }
    bool isSqlite() const noexcept { return dialect_ == Dialect::Sqlite; }

  protected:
    drogon::orm::DbClient* activeClient(const std::string& sql) const;

    drogon::orm::DbClient* writer_{nullptr};
    drogon::orm::DbClient* reader_{nullptr};
    Dialect dialect_{Dialect::Postgres};
    bool inTransaction_{false};
};

class Transaction : public Db
{
  public:
    Transaction(std::shared_ptr<drogon::orm::Transaction> transaction,
                Dialect dialect);
    ~Transaction();

    void commit();
    void rollback();
    drogon::orm::Transaction& raw() const { return *transaction_; }

  private:
    std::shared_ptr<drogon::orm::Transaction> transaction_;
};

}  // namespace dcms::infrastructure
