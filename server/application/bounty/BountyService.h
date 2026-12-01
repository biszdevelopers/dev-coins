#pragma once

#include <json/json.h>

#include <string>

namespace dcms::application {

struct AuthContext;

// Educational bounty lifecycle: listing, claiming, submissions, reviews and
// envelope-backed reward grants.
class BountyService
{
  public:
    static Json::Value listBounties(const AuthContext& context,
                                    const std::string& status,
                                    int limit,
                                    int offset);
    static Json::Value bountyDetail(const AuthContext& context,
                                    const std::string& bountyId);
    static Json::Value createBounty(const AuthContext& context,
                                    const Json::Value& body);
    static Json::Value claimBounty(const AuthContext& context,
                                   const std::string& bountyId);
    static Json::Value createSubmission(const AuthContext& context,
                                        const std::string& bountyId,
                                        const Json::Value& body);
    static Json::Value reviewSubmission(const AuthContext& context,
                                        const std::string& submissionId,
                                        const Json::Value& body);
    static Json::Value listRewards(const AuthContext& context,
                                   int limit,
                                   int offset);
};

}  // namespace dcms::application
