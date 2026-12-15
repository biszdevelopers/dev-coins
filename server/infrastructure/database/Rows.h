#pragma once

#include <drogon/orm/Result.h>
#include <drogon/orm/Row.h>
#include <drogon/orm/Field.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dcms::infrastructure {

// Persistence-neutral row view. Repositories return Rows so callers never
// depend on the database driver's Result, Row, or Field types.
class Field
{
  public:
    explicit Field(drogon::orm::Field field) : field_(std::move(field)) {}

    template <typename T>
    T as() const
    {
        return field_.as<T>();
    }

    bool isNull() const { return field_.isNull(); }

  private:
    drogon::orm::Field field_;
};

class Row
{
  public:
    Row() = default;
    explicit Row(drogon::orm::Row row) : row_(std::move(row)) {}

    Field operator[](const std::string& name) const
    {
        return Field(row_[name]);
    }

    Field operator[](std::size_t index) const
    {
        return Field(row_[index]);
    }

  private:
    drogon::orm::Row row_;
};

class Rows
{
  public:
    Rows() = default;
    Rows(std::nullptr_t) {}
    Rows(const drogon::orm::Result& result)
    {
        affectedRows_ = result.affectedRows();
        insertId_ = result.insertId();
        columnNames_.reserve(result.columns());
        for (std::size_t index = 0; index < result.columns(); ++index)
            columnNames_.push_back(result.columnName(index));
        rows_.reserve(result.size());
        for (const auto& row : result)
            rows_.emplace_back(row);
    }

    bool empty() const { return rows_.empty(); }
    std::size_t size() const { return rows_.size(); }
    std::size_t columns() const { return columnNames_.size(); }
    const std::string& columnName(std::size_t index) const
    {
        return columnNames_[index];
    }
    std::size_t affectedRows() const { return affectedRows_; }
    std::uint64_t insertId() const { return insertId_; }
    const Row& operator[](std::size_t index) const { return rows_[index]; }
    std::vector<Row>::const_iterator begin() const { return rows_.begin(); }
    std::vector<Row>::const_iterator end() const { return rows_.end(); }

  private:
    std::vector<std::string> columnNames_;
    std::size_t affectedRows_{0};
    std::uint64_t insertId_{0};
    std::vector<Row> rows_;
};

}  // namespace dcms::infrastructure
