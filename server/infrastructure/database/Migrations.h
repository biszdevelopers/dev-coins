#pragma once

#include <string>

namespace dcms::infrastructure {

// Applies every database/migrations/*.sql file exactly once, in lexical order,
// each inside its own PostgreSQL transaction.
void runMigrations(const std::string& databaseUrl,
                   const std::string& migrationsDirectory);

}  // namespace dcms::infrastructure
