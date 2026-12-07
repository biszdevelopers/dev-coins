#include "web/controllers/ReportController.h"

#include "application/index/IndexService.h"
#include "application/report/AuditSnapshotService.h"
#include "application/report/ReportService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void ReportController::getSupply(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [](const application::AuthContext& context) {
        requireAnyRole(context,
                       {"ADMIN", "DMC_MEMBER", "EVALUATOR", "AUDITOR"});
        return jsonResponse(
            application::supplyReport(context.member.organizationId));
    }));
}

void ReportController::getAnalytics(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [](const application::AuthContext& context) {
        requireAnyRole(context,
                       {"ADMIN", "DMC_MEMBER", "EVALUATOR", "AUDITOR"});
        return jsonResponse(
            application::analyticsReport(context.member.organizationId));
    }));
}

void ReportController::getAudit(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    const int limit = limitParameter(request, 50);
    const int offset = offsetParameter(request);
    callback(guarded(request,
                     false,
                     [limit, offset](const application::AuthContext& context) {
        requireAnyRole(context,
                       {"AUDITOR", "EVALUATOR", "DMC_MEMBER", "ADMIN"});
        return jsonResponse(application::auditReport(
            context.member.organizationId, limit, offset));
    }));
}

void ReportController::getPublicStats(
    const drogon::HttpRequestPtr&,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guardedPublic([] {
        const auto organization = application::resolvePublicOrganization();
        return jsonResponse(application::publicStatistics(organization));
    }));
}

void ReportController::getAuditVerification(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    const int limit = limitParameter(request, 1000);
    callback(guarded(request,
                     false,
                     [limit](const application::AuthContext& context) {
        requireAnyRole(context,
                       {"AUDITOR", "EVALUATOR", "DMC_MEMBER", "ADMIN"});
        return jsonResponse(application::auditVerification(
            context.member.organizationId, limit));
    }));
}

void ReportController::createSnapshot(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [](const application::AuthContext& context) {
        return jsonResponse(
            application::createAuditSnapshot(context), 201);
    }));
}

void ReportController::listSnapshots(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    const int limit = limitParameter(request, 50);
    callback(guarded(request,
                     false,
                     [limit](const application::AuthContext& context) {
        return jsonResponse(
            application::listAuditSnapshots(context, limit));
    }));
}

void ReportController::verifySnapshot(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     false,
                     [request](const application::AuthContext& context) {
        return jsonResponse(application::verifyAuditSnapshot(
            context, pathParameter(request, "id")));
    }));
}

}  // namespace dcms::web
