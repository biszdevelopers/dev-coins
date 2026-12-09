#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class EvidenceController : public drogon::HttpController<EvidenceController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(EvidenceController::createUpload,
                  "/api/v1/evidence/uploads",
                  drogon::Post);
    ADD_METHOD_TO(EvidenceController::uploadChunk,
                  "/api/v1/evidence/uploads/{id}/chunks",
                  drogon::Put);
    ADD_METHOD_TO(EvidenceController::completeUpload,
                  "/api/v1/evidence/uploads/{id}/complete",
                  drogon::Post);
    ADD_METHOD_TO(EvidenceController::cancelUpload,
                  "/api/v1/evidence/uploads/{id}",
                  drogon::Delete);
    ADD_METHOD_TO(EvidenceController::list, "/api/v1/evidence", drogon::Get);
    ADD_METHOD_TO(EvidenceController::download,
                  "/api/v1/evidence/{id}/download",
                  drogon::Get);
    ADD_METHOD_TO(EvidenceController::review,
                  "/api/v1/evidence/{id}/review",
                  drogon::Post);
    ADD_METHOD_TO(EvidenceController::setRetention,
                  "/api/v1/evidence/{id}/retention",
                  drogon::Post);
    METHOD_LIST_END

    void createUpload(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void uploadChunk(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void completeUpload(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void cancelUpload(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void download(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void review(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void setRetention(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
