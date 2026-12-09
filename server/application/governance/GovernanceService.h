#pragma once

#include <json/json.h>

#include <string>

namespace dcms::application {

struct AuthContext;

// Monetary governance workflow. Every method takes the caller's context for
// organisation scoping, role checks and audit attribution.
class GovernanceService
{
  public:
    static Json::Value listProposals(const AuthContext& context,
                                     const std::string& status,
                                     int limit,
                                     int offset);
    static Json::Value proposalDetail(const AuthContext& context,
                                      const std::string& proposalId);
    static Json::Value createProposal(const AuthContext& context,
                                      const Json::Value& body);
    static Json::Value castVote(const AuthContext& context,
                                const std::string& proposalId,
                                const Json::Value& body);
    static Json::Value cancelProposal(const AuthContext& context,
                                      const std::string& proposalId,
                                      const Json::Value& body);
    static Json::Value thresholds(const AuthContext& context);

    // Closes expired voting windows and executes proposals whose effective
    // date has arrived. Safe to call repeatedly; each proposal is locked.
    static int settleDueProposals();
};

}  // namespace dcms::application
