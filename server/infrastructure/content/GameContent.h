#pragma once

#include <json/json.h>

#include <string>

namespace dcms::infrastructure {

// Reads scenario JSON files from a directory and upserts published scenarios.
// The database must already be initialized.
Json::Value loadGameContent(const std::string& directory);

}  // namespace dcms::infrastructure
