#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class ArchiveController : public drogon::HttpController<ArchiveController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ArchiveController::overview, "/api/v1/archive/overview", drogon::Get);
    ADD_METHOD_TO(ArchiveController::collections, "/api/v1/archive/collections", drogon::Get);
    ADD_METHOD_TO(ArchiveController::catalog, "/api/v1/archive/cards", drogon::Get);
    ADD_METHOD_TO(ArchiveController::cardDetail, "/api/v1/archive/cards/{id}", drogon::Get);
    ADD_METHOD_TO(ArchiveController::binder, "/api/v1/archive/binder", drogon::Get);
    ADD_METHOD_TO(ArchiveController::pull, "/api/v1/archive/pulls", drogon::Post);
    ADD_METHOD_TO(ArchiveController::purchase, "/api/v1/archive/cards/{id}/purchase", drogon::Post);
    ADD_METHOD_TO(ArchiveController::dismantle, "/api/v1/archive/instances/{id}/dismantle",
                  drogon::Post);
    ADD_METHOD_TO(ArchiveController::craft, "/api/v1/archive/craft", drogon::Post);
    ADD_METHOD_TO(ArchiveController::vouchers, "/api/v1/archive/vouchers", drogon::Get);
    ADD_METHOD_TO(ArchiveController::redeemVoucher, "/api/v1/archive/vouchers/{id}/redeem",
                  drogon::Post);
    ADD_METHOD_TO(ArchiveController::customize, "/api/v1/archive/instances/{id}/customize",
                  drogon::Post);
    ADD_METHOD_TO(ArchiveController::wishlist, "/api/v1/archive/wishlist", drogon::Post);
    ADD_METHOD_TO(ArchiveController::scratch, "/api/v1/archive/scratch", drogon::Get);
    ADD_METHOD_TO(ArchiveController::revealScratch, "/api/v1/archive/scratch/{id}/reveal",
                  drogon::Post);
    ADD_METHOD_TO(ArchiveController::achievements, "/api/v1/archive/achievements", drogon::Get);
    ADD_METHOD_TO(ArchiveController::grantAchievement, "/api/v1/archive/achievements/{code}/grant",
                  drogon::Post);
    METHOD_LIST_END

    void overview(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void collections(const drogon::HttpRequestPtr& request,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void catalog(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cardDetail(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void binder(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void pull(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void purchase(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void dismantle(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void craft(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void vouchers(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void redeemVoucher(const drogon::HttpRequestPtr& request,
                       std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void customize(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void wishlist(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void scratch(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void revealScratch(const drogon::HttpRequestPtr& request,
                       std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void achievements(const drogon::HttpRequestPtr& request,
                      std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void grantAchievement(const drogon::HttpRequestPtr& request,
                          std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

} // namespace dcms::web
