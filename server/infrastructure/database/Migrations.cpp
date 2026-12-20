#include "infrastructure/database/Migrations.h"

#include <libpq-fe.h>
#include <sqlite3.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "infrastructure/security/Security.h"

namespace dcms::infrastructure {
namespace {

struct ConnectionCloser
{
    void operator()(PGconn* connection) const
    {
        if (connection != nullptr)
            PQfinish(connection);
    }
};

using Connection = std::unique_ptr<PGconn, ConnectionCloser>;

Connection connect(const std::string& databaseUrl)
{
    Connection connection(PQconnectdb(databaseUrl.c_str()));
    if (!connection || PQstatus(connection.get()) != CONNECTION_OK)
    {
        throw std::runtime_error(
            "cannot connect to PostgreSQL: " +
            std::string(connection ? PQerrorMessage(connection.get())
                                   : "allocation failed"));
    }
    return connection;
}

void executeRaw(PGconn* connection, const std::string& sql,
                const std::string& context)
{
    PGresult* result = PQexec(connection, sql.c_str());
    if (result == nullptr)
        throw std::runtime_error(context + ": " + PQerrorMessage(connection));
    const auto status = PQresultStatus(result);
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK)
    {
        const std::string error = PQresultErrorMessage(result);
        PQclear(result);
        throw std::runtime_error(context + ": " + error);
    }
    PQclear(result);
}

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        throw std::runtime_error("cannot open migration " + path.string());
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

std::vector<std::filesystem::path> migrationFiles(const std::string& directory)
{
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".sql")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    if (files.empty())
        throw std::runtime_error("no migrations found in " + directory);
    return files;
}

struct AdvisoryLock
{
    PGconn* connection;
    bool held;

    ~AdvisoryLock()
    {
        if (!held)
            return;
        try
        {
            executeRaw(connection,
                       "SELECT pg_advisory_unlock(hashtext('dcms_migrations'))",
                       "unlock migrations");
        }
        catch (...)
        {
        }
    }

    void release()
    {
        if (!held)
            return;
        held = false;
        executeRaw(connection,
                   "SELECT pg_advisory_unlock(hashtext('dcms_migrations'))",
                   "unlock migrations");
    }
};

void runPostgresMigrations(const std::string& databaseUrl,
                           const std::string& migrationsDirectory)
{
    if (databaseUrl.empty())
        throw std::runtime_error("DCMS_DATABASE_URL is empty");
    auto connection = connect(databaseUrl);
    executeRaw(connection.get(),
               "SELECT pg_advisory_lock(hashtext('dcms_migrations'))",
               "lock migrations");
    AdvisoryLock lock{connection.get(), true};
    executeRaw(connection.get(),
               "CREATE TABLE IF NOT EXISTS schema_migrations ("
               "version text PRIMARY KEY, applied_at timestamptz NOT NULL DEFAULT now())",
               "create schema_migrations");
    executeRaw(connection.get(),
               "ALTER TABLE schema_migrations "
               "ADD COLUMN IF NOT EXISTS checksum text",
               "add schema_migrations checksum");

    for (const auto& file : migrationFiles(migrationsDirectory))
    {
        const std::string version = file.filename().string();
        const std::string contents = readFile(file);
        const std::string checksum = sha256Hex(contents);
        const char* params[1] = {version.c_str()};
        PGresult* check = PQexecParams(connection.get(),
                                       "SELECT checksum FROM schema_migrations WHERE version = $1",
                                       1,
                                       nullptr,
                                       params,
                                       nullptr,
                                       nullptr,
                                       0);
        if (check == nullptr)
            throw std::runtime_error("migration lookup failed: " +
                                     std::string(PQerrorMessage(connection.get())));
        const bool applied =
            PQresultStatus(check) == PGRES_TUPLES_OK && PQntuples(check) > 0;
        const bool hasChecksum =
            applied && !PQgetisnull(check, 0, 0);
        const std::string storedChecksum =
            hasChecksum ? PQgetvalue(check, 0, 0) : "";
        PQclear(check);
        if (applied)
        {
            if (hasChecksum && storedChecksum != checksum)
                throw std::runtime_error(
                    "migration " + version +
                    " changed after it was applied; add a new migration "
                    "instead of editing history");
            if (!hasChecksum)
            {
                const char* values[2] = {checksum.c_str(), version.c_str()};
                PGresult* backfill = PQexecParams(
                    connection.get(),
                    "UPDATE schema_migrations SET checksum = $1 WHERE version = $2",
                    2,
                    nullptr,
                    values,
                    nullptr,
                    nullptr,
                    0);
                if (backfill == nullptr ||
                    PQresultStatus(backfill) != PGRES_COMMAND_OK)
                {
                    const std::string error =
                        backfill ? PQresultErrorMessage(backfill)
                                 : PQerrorMessage(connection.get());
                    if (backfill)
                        PQclear(backfill);
                    throw std::runtime_error("record checksum " + version +
                                             ": " + error);
                }
                PQclear(backfill);
            }
            std::cout << "skip     " << version << '\n';
            continue;
        }

        std::cout << "apply    " << version << '\n';
        executeRaw(connection.get(), "BEGIN", "begin " + version);
        try
        {
            executeRaw(connection.get(), contents, "apply " + version);
            const char* values[2] = {version.c_str(), checksum.c_str()};
            PGresult* record = PQexecParams(
                connection.get(),
                "INSERT INTO schema_migrations(version, checksum) VALUES ($1, $2)",
                2,
                nullptr,
                values,
                nullptr,
                nullptr,
                0);
            if (record == nullptr ||
                PQresultStatus(record) != PGRES_COMMAND_OK)
            {
                const std::string error =
                    record ? PQresultErrorMessage(record)
                           : PQerrorMessage(connection.get());
                if (record)
                    PQclear(record);
                throw std::runtime_error("record " + version + ": " + error);
            }
            PQclear(record);
            executeRaw(connection.get(), "COMMIT", "commit " + version);
        }
        catch (...)
        {
            try
            {
                executeRaw(connection.get(), "ROLLBACK",
                           "rollback " + version);
            }
            catch (...)
            {
            }
            throw;
        }
    }
    lock.release();
}

struct SqliteCloser
{
    void operator()(sqlite3* database) const
    {
        if (database != nullptr)
            sqlite3_close(database);
    }
};

using Sqlite = std::unique_ptr<sqlite3, SqliteCloser>;

void executeSqlite(sqlite3* database, const std::string& sql,
                   const std::string& context)
{
    char* message = nullptr;
    const int code =
        sqlite3_exec(database, sql.c_str(), nullptr, nullptr, &message);
    if (code != SQLITE_OK)
    {
        const std::string error =
            message != nullptr ? message : sqlite3_errmsg(database);
        sqlite3_free(message);
        throw std::runtime_error(context + ": " + error);
    }
}

std::string sqliteChecksum(sqlite3* database, const std::string& version,
                           bool& applied)
{
    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT checksum FROM schema_migrations WHERE version = ?";
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK)
        throw std::runtime_error(std::string("migration lookup: ") +
                                 sqlite3_errmsg(database));
    sqlite3_bind_text(statement, 1, version.c_str(), -1, SQLITE_TRANSIENT);
    const int code = sqlite3_step(statement);
    std::string checksum;
    if (code == SQLITE_ROW)
    {
        applied = true;
        const unsigned char* text = sqlite3_column_text(statement, 0);
        if (text != nullptr)
            checksum = reinterpret_cast<const char*>(text);
    }
    else if (code != SQLITE_DONE)
    {
        const std::string error = sqlite3_errmsg(database);
        sqlite3_finalize(statement);
        throw std::runtime_error("migration lookup: " + error);
    }
    sqlite3_finalize(statement);
    return checksum;
}

void runSqliteMigrations(const std::string& path,
                         const std::string& migrationsDirectory)
{
    sqlite3* raw = nullptr;
    const int openCode = sqlite3_open_v2(
        path.c_str(), &raw, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    Sqlite database(raw);
    if (openCode != SQLITE_OK)
        throw std::runtime_error(std::string("cannot open SQLite database: ") +
                                 (raw != nullptr ? sqlite3_errmsg(raw) : "allocation failed"));
    sqlite3_busy_timeout(raw, 5000);

    const bool fresh =
        std::filesystem::exists(path) &&
        std::filesystem::file_size(path) == 0;
    if (fresh)
        executeSqlite(raw, "PRAGMA page_size=16384", "set page_size");
    executeSqlite(raw, "PRAGMA foreign_keys=OFF", "disable foreign keys");
    executeSqlite(raw,
                  "CREATE TABLE IF NOT EXISTS schema_migrations ("
                  "version TEXT PRIMARY KEY, checksum TEXT, "
                  "applied_at TEXT NOT NULL DEFAULT "
                  "(strftime('%Y-%m-%dT%H:%M:%fZ','now')))",
                  "create schema_migrations");

    for (const auto& file : migrationFiles(migrationsDirectory))
    {
        const std::string version = file.filename().string();
        const std::string contents = readFile(file);
        const std::string checksum = sha256Hex(contents);

        executeSqlite(raw, "BEGIN IMMEDIATE", "begin " + version);
        try
        {
            bool applied = false;
            const std::string stored = sqliteChecksum(raw, version, applied);
            if (applied)
            {
                if (!stored.empty() && stored != checksum)
                    throw std::runtime_error(
                        "migration " + version +
                        " changed after it was applied; add a new migration "
                        "instead of editing history");
                if (stored.empty())
                {
                    sqlite3_stmt* update = nullptr;
                    if (sqlite3_prepare_v2(raw,
                                           "UPDATE schema_migrations "
                                           "SET checksum = ? WHERE version = ?",
                                           -1, &update, nullptr) != SQLITE_OK)
                        throw std::runtime_error(
                            std::string("record checksum: ") +
                            sqlite3_errmsg(raw));
                    sqlite3_bind_text(update, 1, checksum.c_str(), -1,
                                      SQLITE_TRANSIENT);
                    sqlite3_bind_text(update, 2, version.c_str(), -1,
                                      SQLITE_TRANSIENT);
                    if (sqlite3_step(update) != SQLITE_DONE)
                    {
                        const std::string error = sqlite3_errmsg(raw);
                        sqlite3_finalize(update);
                        throw std::runtime_error("record checksum: " + error);
                    }
                    sqlite3_finalize(update);
                }
                executeSqlite(raw, "COMMIT", "commit " + version);
                std::cout << "skip     " << version << '\n';
                continue;
            }
            std::cout << "apply    " << version << '\n';
            executeSqlite(raw, contents, "apply " + version);
            sqlite3_stmt* record = nullptr;
            if (sqlite3_prepare_v2(raw,
                                   "INSERT INTO schema_migrations(version, checksum) VALUES (?, ?)",
                                   -1, &record, nullptr) != SQLITE_OK)
                throw std::runtime_error(std::string("record migration: ") +
                                         sqlite3_errmsg(raw));
            sqlite3_bind_text(record, 1, version.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(record, 2, checksum.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(record) != SQLITE_DONE)
            {
                const std::string error = sqlite3_errmsg(raw);
                sqlite3_finalize(record);
                throw std::runtime_error("record migration: " + error);
            }
            sqlite3_finalize(record);
            executeSqlite(raw, "COMMIT", "commit " + version);
        }
        catch (...)
        {
            try
            {
                executeSqlite(raw, "ROLLBACK", "rollback " + version);
            }
            catch (...)
            {
            }
            throw;
        }
    }
    executeSqlite(raw, "ANALYZE", "analyze");
    executeSqlite(raw, "PRAGMA foreign_keys=ON", "enable foreign keys");
}

}  // namespace

void runMigrations(const Config& config, const std::string& migrationsDirectory)
{
    if (!config.databasePath.empty())
        runSqliteMigrations(config.databasePath, migrationsDirectory);
    else
        runPostgresMigrations(config.databaseUrl, migrationsDirectory);
}

}  // namespace dcms::infrastructure
