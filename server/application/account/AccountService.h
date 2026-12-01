#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class AccountService
{
  public:
    static Json::Value listWallets(const AuthContext& context,
                                   const std::string& memberUsername);

    static Json::Value listWalletTransactions(const AuthContext& context,
                                              const std::string& walletId,
                                              int limit,
                                              int offset);

    static Json::Value createTransfer(const AuthContext& context,
                                      const std::string& idempotencyKey,
                                      const std::string& recipientUsername,
                                      std::int64_t amount,
                                      const std::string& description);

    static Json::Value getTransaction(const AuthContext& context,
                                      const std::string& transactionId);
};

}  // namespace dcms::application
