#include "infrastructure/database/Db.h"

#include <cctype>
#include <stdexcept>

namespace dcms::infrastructure {

Db::Db(drogon::orm::DbClient* writer, drogon::orm::DbClient* reader,
       Dialect dialect, bool inTransaction)
    : writer_(writer),
      reader_(reader),
      dialect_(dialect),
      inTransaction_(inTransaction)
{
}

drogon::orm::DbClient* Db::activeClient(const std::string& sql) const
{
    if (!inTransaction_ && reader_ != nullptr && detail::isReadStatement(sql))
        return reader_;
    return writer_;
}

std::shared_ptr<Transaction> Db::newTransaction(
    const std::function<void(bool)>& commitCallback) const
{
    if (writer_ == nullptr)
        throw std::runtime_error("database is not initialized");
    auto transaction = writer_->newTransaction(commitCallback);
    return std::make_shared<Transaction>(std::move(transaction), dialect_);
}

drogon::orm::DbClient& Db::rawWriter() const
{
    if (writer_ == nullptr)
        throw std::runtime_error("database is not initialized");
    return *writer_;
}

Transaction::Transaction(
    std::shared_ptr<drogon::orm::Transaction> transaction, Dialect dialect)
    : Db(transaction.get(), transaction.get(), dialect, true),
      transaction_(std::move(transaction))
{
}

Transaction::~Transaction() = default;

void Transaction::commit()
{
    transaction_.reset();
}

void Transaction::rollback()
{
    if (transaction_)
        transaction_->rollback();
    transaction_.reset();
}

}  // namespace dcms::infrastructure
