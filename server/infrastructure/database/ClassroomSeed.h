#pragma once

#include <json/json.h>
#include <string>

#include "infrastructure/configuration/Config.h"

namespace dcms::infrastructure {

// Creates an isolated GAME_SIMULATION organisation. Never touches an existing
// LIVE organisation. Returns a summary containing the one-time teacher
// password.
Json::Value createClassroomOrganization(const Config& config,
                                        const std::string& slug,
                                        const std::string& name);

}  // namespace dcms::infrastructure
