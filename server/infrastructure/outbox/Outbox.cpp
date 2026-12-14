#include "infrastructure/outbox/Outbox.h"

#include <drogon/drogon.h>
#include <drogon/orm/DbClient.h>

#include <memory>
#include <string>
#include <vector>

#include "infrastructure/database/Database.h"
#include "infrastructure/realtime/RealtimeHub.h"
#include "infrastructure/database/repositories/OutboxRepository.h"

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
        auto rows = infrastructure::repositories::OutboxRepository::selectOutboxEvents(transaction);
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

            infrastructure::repositories::OutboxRepository::updateOutboxEvents(transaction, row["id"].as<long long>());
        }
    });

    for (const auto& delivery : deliveries)
        RealtimeHub::publish(delivery.organizationId, delivery.message);
}

}  // namespace dcms::infrastructure
