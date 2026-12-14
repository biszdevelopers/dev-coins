#pragma once

#include <json/json.h>

#include "infrastructure/database/Db.h"

namespace drogon::orm {
class DbClient;
}

namespace dcms::application {

// Exports the authenticated member's own data. Financial journals are
// included because they are the member's transaction history; other members'
// private records are not.
Json::Value exportMemberData(infrastructure::Db& database,
                             const std::string& organizationId,
                             const std::string& memberId);

// Records a deletion request without destroying legally retained financial
// records. Returns the complaint reference.
std::string requestAccountDeletion(infrastructure::Db& database,
                                   const std::string& organizationId,
                                   const std::string& memberId,
                                   const std::string& reason);

}  // namespace dcms::application
