#pragma once

#include <string>
#include <vector>

namespace dcms::domain {

enum class VoteChoice
{
    Approve,
    Reject,
    Abstain,
    Recuse
};

struct EligibleVoter
{
    std::string memberId;
    bool isDmcMember{false};
    bool isEvaluator{false};
};

struct CastVote
{
    std::string voterId;
    VoteChoice choice{VoteChoice::Abstain};
};

struct VotingRules
{
    int quorumBps{5001};
    int approvalBps{5001};
    bool requireEvaluatorForQuorum{true};
    bool requireAllEvaluatorsApproval{false};
    int minimumEvaluatorApprovals{0};
};

struct VotingResult
{
    int eligibleDmcMembers{0};
    int recusedMembers{0};
    int participatingMembers{0};
    int approvals{0};
    int rejections{0};
    int abstentions{0};
    int participatingEvaluators{0};
    int evaluatorCount{0};
    int evaluatorApprovals{0};
    int approvalRatioBps{0};
    bool participationQuorumMet{false};
    bool quorumMet{false};
    bool evaluatorRequirementMet{false};
    bool evaluatorSeatsSufficient{false};
    bool approved{false};
    bool rejected{false};
};

// Recusals remove a member from the effective quorum base. Abstentions count
// for quorum but not for the approval ratio. A proposal can only be marked
// rejected once every non-recused DMC member has participated.
VotingResult evaluateVotes(const std::vector<EligibleVoter>& voters,
                           const std::vector<CastVote>& votes,
                           const VotingRules& rules);

}  // namespace dcms::domain
