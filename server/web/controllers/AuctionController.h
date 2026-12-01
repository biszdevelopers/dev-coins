#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AuctionController : public drogon::HttpController<AuctionController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AuctionController::list, "/api/v1/auctions", drogon::Get);
    ADD_METHOD_TO(AuctionController::create, "/api/v1/auctions", drogon::Post);
    ADD_METHOD_TO(AuctionController::detail,
                  "/api/v1/auctions/{id}",
                  drogon::Get);
    ADD_METHOD_TO(AuctionController::bids,
                  "/api/v1/auctions/{id}/bids",
                  drogon::Post);
    ADD_METHOD_TO(AuctionController::close,
                  "/api/v1/auctions/{id}/close",
                  drogon::Post);
    ADD_METHOD_TO(AuctionController::confirm,
                  "/api/v1/auctions/{id}/confirm",
                  drogon::Post);
    ADD_METHOD_TO(AuctionController::dispute,
                  "/api/v1/auctions/{id}/dispute",
                  drogon::Post);
    ADD_METHOD_TO(AuctionController::resolveDispute,
                  "/api/v1/auctions/{id}/resolve-dispute",
                  drogon::Post);
    METHOD_LIST_END

    void list(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void detail(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void create(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void bids(const drogon::HttpRequestPtr& request,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void close(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void confirm(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void dispute(const drogon::HttpRequestPtr& request,
                 std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void resolveDispute(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
