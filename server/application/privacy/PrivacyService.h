#pragma once

#include <json/json.h>

namespace drogon::orm {
class DbClient;
}

namespace dcms::application {

// Exports the authenticated member's own data. Financial journals are
// included because they are the member's transaction history; other members'
// private records are not.
Json::Value exportMemberData(drogon::orm::DbClient& database,
                             const std::string& organizationId,
                             const std::string& memberId);

// Records a deletion request without destroying legally retained financial
// records. Returns the complaint reference.
std::string requestAccountDeletion(drogon::orm::DbClient& database,
                                   const std::string& organizationId,
                                   const std::string& memberId,
                                   const std::string& reason);

}  // namespace dcms::application
