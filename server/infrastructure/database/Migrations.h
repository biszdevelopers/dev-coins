#pragma once

#include <string>

#include "infrastructure/configuration/Config.h"

namespace dcms::infrastructure {

// Applies the migration directory for the configured dialect. PostgreSQL and
// SQLite have independent histories; each database records its own checksums.
void runMigrations(const Config& config, const std::string& migrationsDirectory);

}  // namespace dcms::infrastructure
