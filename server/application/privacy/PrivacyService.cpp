#include "application/privacy/PrivacyService.h"

#include <drogon/orm/DbClient.h>

#include <stdexcept>
#include <string>

#include "domain/common/Serialization.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

Json::Value rows(const drogon::orm::Result& result)
{
    Json::Value items(Json::arrayValue);
    for (const auto& row : result)
    {
        Json::Value item;
        for (std::size_t i = 0; i < result.columns(); ++i)
        {
            const std::string column = result.columnName(i);
            const auto& field = row[column];
            if (field.isNull())
                item[column] = Json::Value::null;
            else if (column == "simulated")
                item[column] = field.as<bool>();
            else if (column == "amount" || column == "balance" ||
                     column == "quantity")
                item[column] = static_cast<Json::Int64>(field.as<std::int64_t>());
            else
                item[column] = field.as<std::string>();
        }
        items.append(item);
    }
    return items;
}

}  // namespace

Json::Value exportMemberData(drogon::orm::DbClient& database,
                             const std::string& organizationId,
                             const std::string& memberId)
{
    Json::Value exportValue;
    exportValue["exported_at"] = utcNowIso();
    exportValue["notice"] =
        "This export contains your own records. Financial journals may be "
        "retained after account closure where law or audit obligations require it.";

    auto member = database.execSqlSync(
        "SELECT username, display_name, mfa_enabled, status, " +
            web::sqlUtc("created_at") + " AS created_at "
        "FROM members WHERE id = $1 AND organization_id = $2",
        memberId,
        organizationId);
    for (const auto& row : member)
    {
        exportValue["member"]["username"] = row["username"].as<std::string>();
        exportValue["member"]["display_name"] =
            row["display_name"].as<std::string>();
        exportValue["member"]["created_at"] = row["created_at"].as<std::string>();
        exportValue["member"]["status"] = row["status"].as<std::string>();
        exportValue["member"]["mfa_enabled"] = row["mfa_enabled"].as<bool>();
    }

    auto roles = database.execSqlSync(
        "SELECT role_code FROM member_roles WHERE member_id = $1",
        memberId);
    exportValue["roles"] = rows(roles);

    auto wallets = database.execSqlSync(
        "SELECT id::text AS id, kind, currency, balance "
        "FROM wallets WHERE organization_id = $1 AND owner_member_id = $2",
        organizationId,
        memberId);
    exportValue["wallets"] = rows(wallets);

    auto entries = database.execSqlSync(
        "SELECT t.id::text AS transaction_id, t.kind, t.description, "
        "       t.reference_type, t.reference_id::text AS reference_id, "
        "       t.simulated, "
        "       to_char(t.created_at AT TIME ZONE 'UTC', "
        "               'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at, "
        "       e.wallet_id::text AS wallet_id, e.amount "
        "FROM ledger_entries e "
        "JOIN ledger_transactions t ON t.id = e.transaction_id "
        "JOIN wallets w ON w.id = e.wallet_id "
        "WHERE w.organization_id = $1 AND w.owner_member_id = $2 "
        "ORDER BY e.id DESC",
        organizationId,
        memberId);
    exportValue["transactions"] = rows(entries);

    auto orders = database.execSqlSync(
        "SELECT id::text AS id, market_id::text AS market_id, side, "
        "       price, quantity, remaining, status, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM orders "
            "WHERE organization_id = $1 AND member_id = $2 "
            "ORDER BY created_at DESC",
        organizationId,
        memberId);
    exportValue["orders"] = rows(orders);

    auto submissions = database.execSqlSync(
        "SELECT id::text AS id, bounty_id::text AS bounty_id, content, status, "
        "       to_char(created_at AT TIME ZONE 'UTC', "
        "               'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at "
        "FROM submissions WHERE organization_id = $1 AND member_id = $2 "
        "ORDER BY created_at DESC",
        organizationId,
        memberId);
    exportValue["submissions"] = rows(submissions);

    auto rewards = database.execSqlSync(
        "SELECT id::text AS id, bounty_id::text AS bounty_id, "
        "       submission_id::text AS submission_id, amount, "
        "       to_char(created_at AT TIME ZONE 'UTC', "
        "               'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at "
        "FROM reward_grants WHERE organization_id = $1 AND member_id = $2 "
        "ORDER BY created_at DESC",
        organizationId,
        memberId);
    exportValue["rewards"] = rows(rewards);

    auto votes = database.execSqlSync(
        "SELECT proposal_id::text AS proposal_id, vote, reason, "
        "       conflict_disclosed, "
        "       to_char(created_at AT TIME ZONE 'UTC', "
        "               'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at "
        "FROM governance_votes "
        "WHERE organization_id = $1 AND voter_id = $2 "
        "ORDER BY created_at DESC",
        organizationId,
        memberId);
    exportValue["governance_votes"] = rows(votes);

    auto complaints = database.execSqlSync(
        "SELECT id::text AS id, subject, status, "
        "       to_char(created_at AT TIME ZONE 'UTC', "
        "               'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at "
        "FROM complaints WHERE organization_id = $1 AND member_id = $2 "
        "ORDER BY created_at DESC",
        organizationId,
        memberId);
    exportValue["complaints"] = rows(complaints);

    return exportValue;
}

std::string requestAccountDeletion(drogon::orm::DbClient& database,
                                   const std::string& organizationId,
                                   const std::string& memberId,
                                   const std::string& reason)
{
    const std::string subject = "ACCOUNT_DELETION_REQUEST";
    auto result = database.execSqlSync(
        "INSERT INTO complaints (organization_id, member_id, subject, body) "
        "VALUES ($1, $2, $3, $4) RETURNING id::text",
        organizationId,
        memberId,
        subject,
        reason);
    if (result.empty())
        throw std::runtime_error("could not record deletion request");
    return result[0]["id"].as<std::string>();
}

}  // namespace dcms::application
