#pragma once

#include <json/json.h>
#include <string>

#include "infrastructure/configuration/Config.h"

namespace dcms::infrastructure {

// Development-only demo organisation. Idempotent: does nothing if the
// organisation already exists. Refuses to run in production.
Json::Value seedDevelopment(const Config& config);

}  // namespace dcms::infrastructure
