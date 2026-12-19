#include "infrastructure/database/Database.h"

#include <drogon/drogon.h>

#include <algorithm>
#include <condition_variable>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <vector>

namespace dcms::infrastructure {
namespace {

drogon::orm::DbClientPtr gWriter;
drogon::orm::DbClientPtr gReader;
std::unique_ptr<Db> gDb;
Dialect gDialect{Dialect::Postgres};

void applySqlitePragmas(drogon::orm::DbClient& client)
{
    const char* requested = std::getenv("DCMS_SQLITE_SYNCHRONOUS");
    const std::string mode =
        requested != nullptr && std::string(requested) == "NORMAL" ? "NORMAL"
                                                                   : "FULL";
    client.execSqlSync("PRAGMA busy_timeout=5000");
    client.execSqlSync("PRAGMA journal_mode=WAL");
    client.execSqlSync("PRAGMA synchronous=" + mode);
    client.execSqlSync("PRAGMA foreign_keys=ON");
    client.execSqlSync("PRAGMA cache_size=-65536");
    client.execSqlSync("PRAGMA mmap_size=268435456");
    client.execSqlSync("PRAGMA temp_store=MEMORY");
    client.execSqlSync("PRAGMA wal_autocheckpoint=1000");
}

void warmSqliteReaders(drogon::orm::DbClient& client, std::size_t count)
{
    // shortcut: Drogon has no per-connection init hook for SQLite, so every
    // pool slot is occupied concurrently and configured in place. Replace
    // with a driver-level init option when one exists upstream.
    std::mutex mutex;
    std::condition_variable condition;
    std::size_t ready = 0;
    bool go = false;
    std::vector<std::thread> workers;
    workers.reserve(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        workers.emplace_back([&]() {
            {
                std::unique_lock<std::mutex> lock(mutex);
                ++ready;
                condition.notify_all();
                condition.wait(lock, [&] { return go; });
            }
            try
            {
                client.execSqlSync("PRAGMA cache_size=-65536");
                client.execSqlSync("PRAGMA mmap_size=268435456");
                client.execSqlSync("PRAGMA temp_store=MEMORY");
                client.execSqlSync("PRAGMA busy_timeout=5000");
            }
            catch (const std::exception& error)
            {
                LOG_WARN << "SQLite reader warmup skipped: " << error.what();
            }
        });
    }
    {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait(lock, [&] { return ready == count; });
        go = true;
        condition.notify_all();
    }
    for (auto& worker : workers)
        worker.join();
}

}  // namespace

void Database::initialize(const Config& config)
{
    if (gDb)
        return;

    if (!config.databasePath.empty())
    {
        gDialect = Dialect::Sqlite;
        const std::filesystem::path path(config.databasePath);
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path());
        if (config.databasePath.find(';') != std::string::npos)
            throw std::runtime_error(
                "DCMS_DATABASE_PATH must not contain ';'");

        const std::string connection =
            "filename=" + path.generic_string();
        const std::size_t readers = static_cast<std::size_t>(
            std::max(2, config.databasePoolSize));
        gWriter = drogon::orm::DbClient::newSqlite3Client(connection, 1);
        if (!gWriter)
            throw std::runtime_error("could not create the SQLite client");
        applySqlitePragmas(*gWriter);
        gReader = drogon::orm::DbClient::newSqlite3Client(connection, readers);
        if (!gReader)
            throw std::runtime_error("could not create the SQLite reader client");
        // Let the pool open its connections before they are configured.
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        warmSqliteReaders(*gReader, readers);
        LOG_INFO << "SQLite initialised (" << config.databasePath << ", "
                 << readers << " readers)";
    }
    else
    {
        gDialect = Dialect::Postgres;
        gWriter = drogon::orm::DbClient::newPgClient(
            config.databaseUrl,
            static_cast<std::size_t>(config.databasePoolSize));
        gReader = gWriter;
        if (!gWriter)
            throw std::runtime_error("could not create the PostgreSQL client");
        LOG_INFO << "PostgreSQL pool initialized ("
                 << config.databasePoolSize << " connections)";
    }

    gDb = std::make_unique<Db>(gWriter.get(), gReader.get(), gDialect);
    if (gDialect == Dialect::Postgres)
    {
        auto rows = gDb->execSqlSync(
            "SELECT data_type FROM information_schema.columns "
            "WHERE table_schema = 'public' AND ("
            " (table_name = 'organizations' AND column_name = 'id') OR "
            " (table_name = 'audit_events' AND column_name = 'actor_member_id')"
            ")");
        for (const auto& row : rows)
        {
            if (row["data_type"].as<std::string>() == "uuid")
                throw std::runtime_error(
                    "legacy UUID-keyed schema detected; move the database with "
                    "scripts/transfer-db.py into a freshly migrated PostgreSQL "
                    "or SQLite database before starting the server (see "
                    "docs/DEPLOYMENT.md)");
        }
    }
}

Db& Database::client()
{
    if (!gDb)
        throw std::runtime_error("Database::initialize must be called first");
    return *gDb;
}

drogon::orm::DbClientPtr Database::rawWriter()
{
    return gWriter;
}

Dialect Database::dialect()
{
    return gDialect;
}

bool Database::isSqlite()
{
    return gDialect == Dialect::Sqlite;
}

void Database::shutdown()
{
    gDb.reset();
    gReader.reset();
    gWriter.reset();
}

}  // namespace dcms::infrastructure
