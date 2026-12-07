#pragma once

#include <json/json.h>

#include <string>
#include <vector>

#include "infrastructure/configuration/Config.h"

namespace dcms::infrastructure
{

// Offline member administration used by the CLI and the database TUI. These
// commands are the controlled production counterpart to the development seed:
// they can create members and grant roles that the HTTP admin API deliberately
// refuses to mint. Every mutation is written to the audit chain.
//
// Passwords are supplied by the caller and are never logged or returned.

Json::Value createMember(const Config& config, const std::string& username,
                         const std::string& displayName, const std::vector<std::string>& roles,
                         const std::string& password);

Json::Value listMembers(const Config& config);

Json::Value setMemberStatus(const Config& config, const std::string& username,
                            const std::string& status);

Json::Value setMemberRoles(const Config& config, const std::string& username,
                           const std::vector<std::string>& roles);

Json::Value resetMemberPassword(const Config& config, const std::string& username,
                                const std::string& password);

} // namespace dcms::infrastructure
