#include "infrastructure/outbox/Outbox.h"

#include <drogon/drogon.h>
#include <drogon/orm/DbClient.h>

#include <memory>
#include <string>
#include <vector>

#include "infrastructure/database/Database.h"
#include "infrastructure/realtime/RealtimeHub.h"

namespace dcms::infrastructure {
namespace {

struct Delivery
{
    std::string organizationId;
    Json::Value message;
};

}  // namespace

void processOutboxOnce()
{
    std::vector<Delivery> deliveries;
    inTransaction([&](infrastructure::Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT id, organization_id::text AS organization_id, topic "
            "FROM outbox_events WHERE processed_at IS NULL "
            "ORDER BY id ASC LIMIT 100 FOR UPDATE SKIP LOCKED");
        for (const auto& row : rows)
        {
            // Clients only need a hint to refresh their own authorisation-
            // scoped data. Forwarding the payload here would leak audit
            // details (amounts, reasons, counterparties) to every member.
            Json::Value message;
            message["type"] = "event";
            message["topic"] = row["topic"].as<std::string>();
            deliveries.push_back(Delivery{
                row["organization_id"].as<std::string>(), message});

            transaction.execSqlSync(
                "UPDATE outbox_events SET processed_at = now() WHERE id = $1",
                row["id"].as<long long>());
        }
    });

    for (const auto& delivery : deliveries)
        RealtimeHub::publish(delivery.organizationId, delivery.message);
}

}  // namespace dcms::infrastructure
