#include "application/privacy/PrivacyService.h"

#include <drogon/orm/DbClient.h>

#include <stdexcept>
#include <string>

#include "domain/common/Serialization.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/PrivacyServiceRepository.h"

namespace dcms::application {
namespace {

Json::Value rows(const dcms::infrastructure::Rows& result)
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

Json::Value exportMemberData(infrastructure::Db& database,
                             const std::string& organizationId,
                             const std::string& memberId)
{
    Json::Value exportValue;
    exportValue["exported_at"] = utcNowIso();
    exportValue["notice"] =
        "This export contains your own records. Financial journals may be "
        "retained after account closure where law or audit obligations require it.";

    auto member = infrastructure::repositories::PrivacyServiceRepository::selectMembers(database, memberId, organizationId);
    for (const auto& row : member)
    {
        exportValue["member"]["username"] = row["username"].as<std::string>();
        exportValue["member"]["display_name"] =
            row["display_name"].as<std::string>();
        exportValue["member"]["created_at"] = row["created_at"].as<std::string>();
        exportValue["member"]["status"] = row["status"].as<std::string>();
        exportValue["member"]["mfa_enabled"] = row["mfa_enabled"].as<bool>();
    }

    auto roles = infrastructure::repositories::PrivacyServiceRepository::selectMemberRoles(database, memberId);
    exportValue["roles"] = rows(roles);

    auto wallets = infrastructure::repositories::PrivacyServiceRepository::selectWallets(database, organizationId, memberId);
    exportValue["wallets"] = rows(wallets);

    auto entries = infrastructure::repositories::PrivacyServiceRepository::selectLedgerEntries(database, organizationId, memberId);
    exportValue["transactions"] = rows(entries);

    auto orders = infrastructure::repositories::PrivacyServiceRepository::selectOrders(database, organizationId, memberId);
    exportValue["orders"] = rows(orders);

    auto submissions = infrastructure::repositories::PrivacyServiceRepository::selectSubmissions(database, organizationId, memberId);
    exportValue["submissions"] = rows(submissions);

    auto rewards = infrastructure::repositories::PrivacyServiceRepository::selectRewardGrants(database, organizationId, memberId);
    exportValue["rewards"] = rows(rewards);

    auto votes = infrastructure::repositories::PrivacyServiceRepository::selectGovernanceVotes(database, organizationId, memberId);
    exportValue["governance_votes"] = rows(votes);

    auto complaints = infrastructure::repositories::PrivacyServiceRepository::selectComplaints(database, organizationId, memberId);
    exportValue["complaints"] = rows(complaints);

    return exportValue;
}

std::string requestAccountDeletion(infrastructure::Db& database,
                                   const std::string& organizationId,
                                   const std::string& memberId,
                                   const std::string& reason)
{
    const std::string subject = "ACCOUNT_DELETION_REQUEST";
    auto result = infrastructure::repositories::PrivacyServiceRepository::insertComplaints(database, organizationId, memberId, subject, reason);
    if (result.empty())
        throw std::runtime_error("could not record deletion request");
    return result[0]["id"].as<std::string>();
}

}  // namespace dcms::application
