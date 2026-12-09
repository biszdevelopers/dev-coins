#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class ContentProposalController
    : public drogon::HttpController<ContentProposalController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ContentProposalController::list, "/api/v1/content/proposals",
                  drogon::Get);
    ADD_METHOD_TO(ContentProposalController::create, "/api/v1/content/proposals",
                  drogon::Post);
    ADD_METHOD_TO(ContentProposalController::review,
                  "/api/v1/content/proposals/{id}/review", drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void review(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
