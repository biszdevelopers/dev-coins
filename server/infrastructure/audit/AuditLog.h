#pragma once
#include "infrastructure/database/Db.h"

#include <json/json.h>

#include <string>

namespace drogon::orm {
class Transaction;
}

namespace dcms::infrastructure {

// Append-only, hash-chained audit trail. Must be called inside the same
// database transaction as the action it records, while holding the
// organisation's audit head row lock.
void appendAuditEvent(infrastructure::Transaction& transaction,
                      const std::string& organizationId,
                      const std::string& actorMemberId,
                      const std::string& eventType,
                      const std::string& referenceType,
                      const std::string& referenceId,
                      const Json::Value& payload);

// Verifies the stored chain and returns a JSON report. Read-only.
Json::Value verifyAuditChain(const std::string& organizationId,
                             int limit);

}  // namespace dcms::infrastructure
