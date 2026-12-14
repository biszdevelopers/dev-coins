#include "web/controllers/PrivacyController.h"

#include <json/json.h>

#include "application/privacy/PrivacyService.h"
#include "domain/common/Serialization.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void PrivacyController::exportData(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [](const application::AuthContext& ctx) {
        auto body = application::exportMemberData(
            infrastructure::Database::client(),
            ctx.member.organizationId,
            ctx.member.id);
        auto response = jsonResponse(body);
        response->addHeader("Content-Disposition",
                            "attachment; filename=\"dcms-export.json\"");
        return response;
    }));
}

void PrivacyController::requestDeletion(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& ctx) {
        requireJsonContentType(request);
        const auto body = jsonBody(request);
        const std::string reason = requireString(body, "reason", 2000);
        const std::string complaintId = infrastructure::inTransaction(
            [&](infrastructure::Transaction& tx) -> std::string {
                const std::string id = application::requestAccountDeletion(
                    tx, ctx.member.organizationId, ctx.member.id, reason);
                Json::Value payload;
                payload["complaint_id"] = id;
                payload["reason"] = reason;
                infrastructure::appendAuditEvent(
                    tx,
                    ctx.member.organizationId,
                    ctx.member.id,
                    "ACCOUNT_DELETION_REQUESTED",
                    "complaint",
                    id,
                    payload);
                return id;
            });

        Json::Value response;
        response["complaint_id"] = complaintId;
        response["status"] = "OPEN";
        response["notice"] =
            "Your request has been recorded for review. Financial and audit "
            "records may be retained where required by law or legitimate audit "
            "obligations; personal profile fields will be handled according to "
            "the published privacy procedure.";
        return jsonResponse(response, 202);
    }));
}

}  // namespace dcms::web
