#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace dcms::infrastructure {

enum class Dialect
{
    Postgres,
    Sqlite
};

// The exact SQL sent to the engine plus, for SQLite, the parameter number
// each `?` binds to. Binding by the original `$n` means statement order and
// repeated placeholders do not matter.
struct TranslatedSql
{
    std::string text;
    std::vector<std::size_t> parameterOrder;
};

Dialect detectDialect(const std::string& urlOrPath);
const char* dialectName(Dialect dialect);

// PostgreSQL expression formatting a timestamp column as ISO-8601 UTC text.
// The SQLite translation rewrites it to the stored text value.
std::string sqlUtc(const std::string& column);

// PostgreSQL SQL passes through untouched. SQLite receives a translated
// statement: casts removed, engine functions rewritten, `$n` replaced with
// `?`. Results are cached because the statement set is small.
TranslatedSql translateSql(const std::string& sql, Dialect dialect);
const TranslatedSql& translateSqlCached(const std::string& sql,
                                        Dialect dialect);

}  // namespace dcms::infrastructure
