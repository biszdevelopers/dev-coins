#pragma once

#include <drogon/HttpController.h>

#include <functional>

namespace dcms::web {

class AccountController : public drogon::HttpController<AccountController>
{
  public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(AccountController::listWallets,
                  "/api/v1/wallets",
                  drogon::Get);
    ADD_METHOD_TO(AccountController::listWalletTransactions,
                  "/api/v1/wallets/{id}/transactions",
                  drogon::Get);
    ADD_METHOD_TO(AccountController::createTransfer,
                  "/api/v1/transfers",
                  drogon::Post);
    ADD_METHOD_TO(AccountController::getTransaction,
                  "/api/v1/transactions/{id}",
                  drogon::Get);
    METHOD_LIST_END

    void listWallets(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void listWalletTransactions(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void createTransfer(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void getTransaction(
        const drogon::HttpRequestPtr& request,
        std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace dcms::web
