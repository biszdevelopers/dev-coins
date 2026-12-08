#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web
{

class CardMarketController : public drogon::HttpController<CardMarketController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(CardMarketController::listings, "/api/v1/card-market/listings", drogon::Get);
    ADD_METHOD_TO(CardMarketController::myListings, "/api/v1/card-market/listings/mine",
                  drogon::Get);
    ADD_METHOD_TO(CardMarketController::listCard, "/api/v1/card-market/listings", drogon::Post);
    ADD_METHOD_TO(CardMarketController::cancelListing, "/api/v1/card-market/listings/{id}/cancel",
                  drogon::Post);
    ADD_METHOD_TO(CardMarketController::buyListing, "/api/v1/card-market/listings/{id}/buy",
                  drogon::Post);
    ADD_METHOD_TO(CardMarketController::offers, "/api/v1/card-market/offers", drogon::Get);
    ADD_METHOD_TO(CardMarketController::makeOffer, "/api/v1/card-market/offers", drogon::Post);
    ADD_METHOD_TO(CardMarketController::respondOffer, "/api/v1/card-market/offers/{id}/respond",
                  drogon::Post);
    ADD_METHOD_TO(CardMarketController::swaps, "/api/v1/card-market/swaps", drogon::Get);
    ADD_METHOD_TO(CardMarketController::proposeSwap, "/api/v1/card-market/swaps", drogon::Post);
    ADD_METHOD_TO(CardMarketController::respondSwap, "/api/v1/card-market/swaps/{id}/respond",
                  drogon::Post);
    ADD_METHOD_TO(CardMarketController::sales, "/api/v1/card-market/sales", drogon::Get);
    METHOD_LIST_END

    void listings(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void myListings(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void listCard(const drogon::HttpRequestPtr& request,
                  std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void cancelListing(const drogon::HttpRequestPtr& request,
                       std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void buyListing(const drogon::HttpRequestPtr& request,
                    std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void offers(const drogon::HttpRequestPtr& request,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void makeOffer(const drogon::HttpRequestPtr& request,
                   std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void respondOffer(const drogon::HttpRequestPtr& request,
                      std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void swaps(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void proposeSwap(const drogon::HttpRequestPtr& request,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void respondSwap(const drogon::HttpRequestPtr& request,
                     std::function<void(const drogon::HttpResponsePtr&)>&& callback);
    void sales(const drogon::HttpRequestPtr& request,
               std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

} // namespace dcms::web
