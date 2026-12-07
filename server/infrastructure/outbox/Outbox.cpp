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
    inTransaction([&](drogon::orm::Transaction& transaction) {
        auto rows = transaction.execSqlSync(
            "SELECT id, organization_id::text AS organization_id, topic, "
            "       payload::text AS payload "
            "FROM outbox_events WHERE processed_at IS NULL "
            "ORDER BY id ASC LIMIT 100 FOR UPDATE SKIP LOCKED");
        for (const auto& row : rows)
        {
            Json::Value payload;
            Json::CharReaderBuilder builder;
            std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
            std::string errors;
            const std::string text = row["payload"].as<std::string>();
            if (!reader->parse(
                    text.data(), text.data() + text.size(), &payload, &errors))
                payload = Json::Value(Json::objectValue);

            Json::Value message;
            message["type"] = "event";
            message["topic"] = row["topic"].as<std::string>();
            message["payload"] = payload;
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
