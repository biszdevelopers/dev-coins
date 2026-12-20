#include "infrastructure/database/Dialect.h"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <regex>
#include <stdexcept>
#include <unordered_map>

namespace dcms::infrastructure {
namespace {

constexpr const char* kSqliteNow =
    "strftime('%Y-%m-%dT%H:%M:%fZ','now')";
constexpr const char* kSqliteNowOpen =
    "strftime('%Y-%m-%dT%H:%M:%fZ','now'";

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string replaceAll(std::string text, const std::regex& pattern,
                       const std::string& replacement)
{
    return std::regex_replace(text, pattern, replacement);
}

std::string unitName(const std::string& unit)
{
    const std::string lower = lowerCopy(unit);
    if (lower == "sec" || lower == "secs" || lower == "second" ||
        lower == "seconds")
        return "seconds";
    if (lower == "min" || lower == "mins" || lower == "minute" ||
        lower == "minutes")
        return "minutes";
    if (lower == "hour" || lower == "hours")
        return "hours";
    if (lower == "day" || lower == "days")
        return "days";
    if (lower == "week" || lower == "weeks")
        return "weeks";
    return lower;
}

std::string makeInterval(std::string sql, const std::string& sign)
{
    static const std::regex pattern(
        R"(now\(\)\s*([+-])\s*make_interval\(\s*(\w+)\s*=>\s*([^)]+)\))",
        std::regex::icase);
    std::string output;
    auto begin = std::sregex_iterator(sql.begin(), sql.end(), pattern);
    auto end = std::sregex_iterator();
    std::size_t cursor = 0;
    for (auto it = begin; it != end; ++it)
    {
        const std::smatch& match = *it;
        output += match.prefix().str();
        const std::string direction = sign.empty() ? match[1].str() : sign;
        const std::string unit = unitName(match[2].str());
        std::string expression = match[3].str();
        while (!expression.empty() && expression.front() == ' ')
            expression.erase(expression.begin());
        while (!expression.empty() && expression.back() == ' ')
            expression.pop_back();
        output += std::string(kSqliteNowOpen) + ",'" + direction + "' || (" +
                  expression + ") || ' " + unit + "')";
        cursor = static_cast<std::size_t>(match.position() + match.length());
    }
    output += sql.substr(cursor);
    return output;
}

std::string rewriteForSqlite(std::string sql)
{
    // Normalise timestamp inputs to the canonical stored ISO-8601 UTC form
    // before removing PostgreSQL casts.
    sql = replaceAll(
        sql,
        std::regex(R"(NULLIF\(\s*(\$\d+)\s*,\s*''\s*\)\s*::\s*timestamptz)",
                   std::regex::icase),
        "strftime('%Y-%m-%dT%H:%M:%fZ', NULLIF($1, ''))");
    sql = replaceAll(
        sql,
        std::regex(R"((\$\d+)(?:\s*::\s*text)?\s*::\s*timestamptz)",
                   std::regex::icase),
        "strftime('%Y-%m-%dT%H:%M:%fZ', $1)");

    // Remove the remaining PostgreSQL casts so later rewrites see plain names.
    sql = replaceAll(
        sql,
        std::regex(R"(::\s*(?:text\[\]|timestamp(?: with time zone)?|timestamptz|interval|numeric(?:\(\d+,\s*\d+\))?|double precision|boolean|bigserial|bigint|smallint|integer|jsonb|json|char(?:\(\d+\))?|varchar(?:\(\d+\))?|float8|float4|real|date|uuid|int|text|bool)(?![\w]))",
                   std::regex::icase),
        "");

    // Timestamps are stored as ISO-8601 UTC text, so formatting is a no-op.
    sql = replaceAll(
        sql,
        std::regex(R"(to_char\(\s*([A-Za-z_][\w.]*)\s+AT\s+TIME\s+ZONE\s+'UTC'\s*,\s*'[^']*'\s*\))",
                   std::regex::icase),
        "$1");
    sql = replaceAll(
        sql,
        std::regex(R"(to_char\(\s*([A-Za-z_][\w.]*)\s*,\s*'YYYY-MM-DD'\s*\))",
                   std::regex::icase),
        "$1");
    sql = replaceAll(
        sql,
        std::regex(R"(array_to_json\(\s*([A-Za-z_][\w.]*)\s*\))",
                   std::regex::icase),
        "$1");
    sql = replaceAll(
        sql,
        std::regex(R"(to_timestamp\(\s*([^()]+?)\s*\))",
                   std::regex::icase),
        "strftime('%Y-%m-%dT%H:%M:%fZ', $1, 'unixepoch')");
    sql = replaceAll(
        sql,
        std::regex(R"(extract\(\s*epoch\s+from\s+now\(\)\s*\))",
                   std::regex::icase),
        "CAST(strftime('%s','now') || substr(strftime('%f','now'), 3) "
        "AS REAL)");
    sql = replaceAll(
        sql,
        std::regex(R"(extract\(\s*epoch\s+from\s+([A-Za-z_][\w.]*)\s*\))",
                   std::regex::icase),
        "CAST(strftime('%s', $1) || substr(strftime('%f', $1), 3) AS REAL)");
    sql = replaceAll(
        sql,
        std::regex(R"(date_trunc\(\s*'week'\s*,\s*now\(\)\s*\))",
                   std::regex::icase),
        "date('now','weekday 0','-6 days')");

    // now() + make_interval(unit => value)
    sql = makeInterval(sql, "");

    // now() + ($n * interval '1 hour')
    sql = replaceAll(
        sql,
        std::regex(R"(now\(\)\s*\+\s*\(\s*([^()]*?)\s*\*\s*interval\s*'(\d+)\s+(\w+)'\s*\))",
                   std::regex::icase),
        std::string(kSqliteNowOpen) + ",'+' || (($1) * $2) || ' $3')");

    // now() +/- interval 'N unit'
    sql = replaceAll(
        sql,
        std::regex(R"(now\(\)\s*\+\s*interval\s*'(\d+)\s+(\w+)')",
                   std::regex::icase),
        std::string(kSqliteNowOpen) + ",'+$1 $2')");
    sql = replaceAll(
        sql,
        std::regex(R"(now\(\)\s*-\s*interval\s*'(\d+)\s+(\w+)')",
                   std::regex::icase),
        std::string(kSqliteNowOpen) + ",'-$1 $2')");

    // column +/- interval 'N unit'
    sql = replaceAll(
        sql,
        std::regex(R"(([A-Za-z_][\w.]*)\s*\+\s*interval\s*'(\d+)\s+(\w+)')",
                   std::regex::icase),
        "strftime('%Y-%m-%dT%H:%M:%fZ',$1,'+$2 $3')");
    sql = replaceAll(
        sql,
        std::regex(R"(([A-Za-z_][\w.]*)\s*-\s*interval\s*'(\d+)\s+(\w+)')",
                   std::regex::icase),
        "strftime('%Y-%m-%dT%H:%M:%fZ',$1,'-$2 $3')");

    // Remaining now() calls.
    sql = replaceAll(sql, std::regex(R"(now\(\))", std::regex::icase),
                     kSqliteNow);
    sql = replaceAll(sql, std::regex(R"(\bCURRENT_DATE\b)", std::regex::icase),
                     "date('now')");

    sql = replaceAll(
        sql,
        std::regex(R"(([A-Za-z_][\w.]*)\s*=\s*ANY\s*\(\s*string_to_array\(\s*(\$\d+)\s*,\s*','\s*\)\s*\))",
                   std::regex::icase),
        "instr(',' || $2 || ',', ',' || $1 || ',') > 0");

    sql = replaceAll(sql, std::regex(R"(\bGREATEST\s*\()", std::regex::icase),
                     "MAX(");
    sql = replaceAll(sql, std::regex(R"(\bLEAST\s*\()", std::regex::icase),
                     "MIN(");
    sql = replaceAll(sql, std::regex(R"(\bstring_agg\s*\()", std::regex::icase),
                     "group_concat(");
    sql = replaceAll(sql, std::regex(R"(\bILIKE\b)", std::regex::icase),
                     "LIKE");
    sql = replaceAll(
        sql,
        std::regex(R"(\s+FOR\s+(?:NO\s+KEY\s+)?UPDATE(?:\s+OF\s+[\w.]+)?(?:\s+(?:NOWAIT|SKIP\s+LOCKED))?)",
                   std::regex::icase),
        "");
    return sql;
}

TranslatedSql replacePlaceholders(const std::string& sql)
{
    TranslatedSql result;
    result.text.reserve(sql.size());
    std::size_t index = 0;
    while (index < sql.size())
    {
        const char current = sql[index];
        if (current == '\'' || current == '"')
        {
            const char quote = current;
            result.text.push_back(current);
            ++index;
            while (index < sql.size())
            {
                result.text.push_back(sql[index]);
                if (sql[index] == quote)
                {
                    if (index + 1 < sql.size() && sql[index + 1] == quote)
                    {
                        result.text.push_back(sql[index + 1]);
                        index += 2;
                        continue;
                    }
                    ++index;
                    break;
                }
                ++index;
            }
            continue;
        }
        if (current == '$' && index + 1 < sql.size() &&
            std::isdigit(static_cast<unsigned char>(sql[index + 1])))
        {
            std::size_t end = index + 1;
            std::size_t number = 0;
            while (end < sql.size() &&
                   std::isdigit(static_cast<unsigned char>(sql[end])))
            {
                number = number * 10 + static_cast<std::size_t>(sql[end] - '0');
                ++end;
            }
            if (number == 0)
                throw std::runtime_error("invalid SQL placeholder in: " + sql);
            result.text.push_back('?');
            result.parameterOrder.push_back(number);
            index = end;
            continue;
        }
        result.text.push_back(current);
        ++index;
    }
    return result;
}

}  // namespace

Dialect detectDialect(const std::string& urlOrPath)
{
    const std::string lower = lowerCopy(urlOrPath);
    if (lower.rfind("postgres://", 0) == 0 ||
        lower.rfind("postgresql://", 0) == 0)
        return Dialect::Postgres;
    return Dialect::Sqlite;
}

const char* dialectName(Dialect dialect)
{
    return dialect == Dialect::Postgres ? "postgresql" : "sqlite";
}

std::string sqlUtc(const std::string& column)
{
    return "to_char(" + column +
           " AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"')";
}

TranslatedSql translateSql(const std::string& sql, Dialect dialect)
{
    if (dialect == Dialect::Postgres)
    {
        // Integer identities replaced uuid columns. The explicit casts stay,
        // but target bigint so NULLIF(...) keeps a determinate type.
        return TranslatedSql{
            replaceAll(sql, std::regex(R"(::\s*uuid\b)", std::regex::icase),
                       "::bigint"),
            {}};
    }
    return replacePlaceholders(rewriteForSqlite(sql));
}

const TranslatedSql& translateSqlCached(const std::string& sql, Dialect dialect)
{
    static std::mutex mutex;
    static std::unordered_map<std::string, TranslatedSql> cache;
    const std::string key =
        std::string(dialect == Dialect::Postgres ? "p:" : "s:") + sql;
    std::lock_guard<std::mutex> lock(mutex);
    auto found = cache.find(key);
    if (found != cache.end())
        return found->second;
    auto inserted = cache.emplace(key, translateSql(sql, dialect));
    return inserted.first->second;
}

}  // namespace dcms::infrastructure
