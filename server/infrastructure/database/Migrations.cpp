#include "infrastructure/database/Migrations.h"

#include <libpq-fe.h>

#include <algorithm>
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

}  // namespace

void runMigrations(const std::string& databaseUrl,
                   const std::string& migrationsDirectory)
{
    auto connection = connect(databaseUrl);
    executeRaw(connection.get(),
               "CREATE TABLE IF NOT EXISTS schema_migrations ("
               "version text PRIMARY KEY, applied_at timestamptz NOT NULL DEFAULT now())",
               "create schema_migrations");
    executeRaw(connection.get(),
               "ALTER TABLE schema_migrations "
               "ADD COLUMN IF NOT EXISTS checksum text",
               "add schema_migrations checksum");
    // Two replicas starting at once must not apply the same migration twice.
    executeRaw(connection.get(),
               "SELECT pg_advisory_lock(hashtext('dcms_migrations'))",
               "lock migrations");

    std::vector<std::filesystem::path> files;
    for (const auto& entry :
         std::filesystem::directory_iterator(migrationsDirectory))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".sql")
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    if (files.empty())
        throw std::runtime_error("no migrations found in " +
                                 migrationsDirectory);

    for (const auto& file : files)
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
    executeRaw(connection.get(),
               "SELECT pg_advisory_unlock(hashtext('dcms_migrations'))",
               "unlock migrations");
}

}  // namespace dcms::infrastructure
