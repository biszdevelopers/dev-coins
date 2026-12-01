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
        const char* params[1] = {version.c_str()};
        PGresult* check = PQexecParams(connection.get(),
                                       "SELECT 1 FROM schema_migrations WHERE version = $1",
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
        PQclear(check);
        if (applied)
        {
            std::cout << "skip     " << version << '\n';
            continue;
        }

        std::cout << "apply    " << version << '\n';
        executeRaw(connection.get(), "BEGIN", "begin " + version);
        try
        {
            executeRaw(connection.get(), readFile(file), "apply " + version);
            PGresult* record = PQexecParams(
                connection.get(),
                "INSERT INTO schema_migrations(version) VALUES ($1)",
                1,
                nullptr,
                params,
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
}

}  // namespace dcms::infrastructure
