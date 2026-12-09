#pragma once

#include <json/json.h>

#include <string>

namespace dcms::infrastructure {

// Reads scenario JSON files from a directory and upserts published scenarios.
// The database must already be initialized.
Json::Value loadGameContent(const std::string& directory);

// Validates a single scenario document or definition using the same rules as
// the content loader. Throws std::runtime_error with a readable message.
void validateGameScenario(const Json::Value& item);

}  // namespace dcms::infrastructure
