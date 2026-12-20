#include <gtest/gtest.h>

#include <string>

#include "infrastructure/database/Dialect.h"

namespace {

using dcms::infrastructure::Dialect;
using dcms::infrastructure::translateSql;

}  // namespace

TEST(DialectSqliteTest, ExtractEpochKeepsMilliseconds)
{
    const auto translated = translateSql(
        "SELECT extract(epoch FROM t.created_at)::double precision "
        "FROM trades t",
        Dialect::Sqlite);
    EXPECT_EQ(
        "SELECT CAST(strftime('%s', t.created_at) || "
        "substr(strftime('%f', t.created_at), 3) AS REAL) FROM trades t",
        translated.text);
    EXPECT_TRUE(translated.parameterOrder.empty());
}

TEST(DialectSqliteTest, ExtractEpochNowKeepsMilliseconds)
{
    const auto translated =
        translateSql("SELECT extract(epoch FROM now())", Dialect::Sqlite);
    EXPECT_EQ("SELECT CAST(strftime('%s','now') || "
              "substr(strftime('%f','now'), 3) AS REAL)",
              translated.text);
}
