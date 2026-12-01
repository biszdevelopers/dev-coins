#include "infrastructure/database/Database.h"

#include <drogon/drogon.h>

#include <stdexcept>

namespace dcms::infrastructure {
namespace {
drogon::orm::DbClientPtr gClient;
}

void Database::initialize(const Config& config)
{
    if (gClient)
        return;
    gClient = drogon::orm::DbClient::newPgClient(
        config.databaseUrl, static_cast<std::size_t>(config.databasePoolSize));
    if (!gClient)
        throw std::runtime_error("could not create the PostgreSQL client");
    LOG_INFO << "PostgreSQL pool initialized (" << config.databasePoolSize
             << " connections)";
}

const drogon::orm::DbClientPtr& Database::client()
{
    if (!gClient)
        throw std::runtime_error("Database::initialize must be called first");
    return gClient;
}

}  // namespace dcms::infrastructure
