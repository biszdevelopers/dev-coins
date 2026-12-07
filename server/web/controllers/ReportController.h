#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class ReportController : public drogon::HttpController<ReportController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ReportController::getSupply,
                  "/api/v1/reports/supply",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::getAnalytics,
                  "/api/v1/reports/analytics",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::getAudit,
                  "/api/v1/reports/audit",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::getPublicStats,
                  "/api/v1/public/stats",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::getAuditVerification,
                  "/api/v1/audit/verify",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::createSnapshot,
                  "/api/v1/audit/snapshots",
                  drogon::Post);
    ADD_METHOD_TO(ReportController::listSnapshots,
                  "/api/v1/audit/snapshots",
                  drogon::Get);
    ADD_METHOD_TO(ReportController::verifySnapshot,
                  "/api/v1/audit/snapshots/{id}/verify",
                  drogon::Get);
    METHOD_LIST_END

    void getSupply(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getAnalytics(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getAudit(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getPublicStats(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void getAuditVerification(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void createSnapshot(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listSnapshots(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void verifySnapshot(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
