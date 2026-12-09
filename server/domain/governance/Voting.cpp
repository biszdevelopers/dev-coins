#include "domain/governance/Voting.h"

#include <map>
#include <stdexcept>

namespace dcms::domain {

VotingResult evaluateVotes(const std::vector<EligibleVoter>& voters,
                           const std::vector<CastVote>& votes,
                           const VotingRules& rules)
{
    if (rules.quorumBps <= 0 || rules.quorumBps > 10000 ||
        rules.approvalBps <= 0 || rules.approvalBps > 10000)
        throw std::invalid_argument("voting thresholds must be between 1 and 10000 bps");

    std::map<std::string, EligibleVoter> eligible;
    for (const auto& voter : voters)
    {
        if (voter.isDmcMember)
            eligible[voter.memberId] = voter;
    }

    VotingResult result;
    result.eligibleDmcMembers = static_cast<int>(eligible.size());
    for (const auto& entry : eligible)
    {
        if (entry.second.isEvaluator)
            ++result.evaluatorCount;
    }

    std::map<std::string, VoteChoice> cast;
    for (const auto& vote : votes)
    {
        auto voter = eligible.find(vote.voterId);
        if (voter == eligible.end())
            continue;
        if (!cast.emplace(vote.voterId, vote.choice).second)
            throw std::invalid_argument("a member may vote only once");
    }

    int recusedEvaluators = 0;

    for (const auto& entry : cast)
    {
        const auto& voter = eligible.at(entry.first);
        switch (entry.second)
        {
            case VoteChoice::Approve:
                ++result.approvals;
                ++result.participatingMembers;
                if (voter.isEvaluator)
                    ++result.participatingEvaluators;
                break;
            case VoteChoice::Reject:
                ++result.rejections;
                ++result.participatingMembers;
                if (voter.isEvaluator)
                    ++result.participatingEvaluators;
                break;
            case VoteChoice::Abstain:
                ++result.abstentions;
                ++result.participatingMembers;
                if (voter.isEvaluator)
                    ++result.participatingEvaluators;
                break;
            case VoteChoice::Recuse:
                ++result.recusedMembers;
                if (voter.isEvaluator)
                    ++recusedEvaluators;
                break;
        }
    }

    const int effectiveEligible = result.eligibleDmcMembers - result.recusedMembers;
    if (effectiveEligible > 0)
    {
        result.participationQuorumMet =
            static_cast<long long>(result.participatingMembers) * 10000 >=
            static_cast<long long>(effectiveEligible) * rules.quorumBps;
    }

    const int decided = result.approvals + result.rejections;
    if (decided > 0)
        result.approvalRatioBps = static_cast<int>(
            static_cast<long long>(result.approvals) * 10000 / decided);

    result.evaluatorRequirementMet =
        !rules.requireEvaluatorForQuorum || result.participatingEvaluators > 0;
    int approvingEvaluators = 0;
    for (const auto& entry : cast)
    {
        if (entry.second == VoteChoice::Approve &&
            eligible.at(entry.first).isEvaluator)
            ++approvingEvaluators;
    }
    result.evaluatorApprovals = approvingEvaluators;
    if (rules.requireAllEvaluatorsApproval)
    {
        result.evaluatorRequirementMet =
            result.evaluatorRequirementMet &&
            approvingEvaluators == result.evaluatorCount - recusedEvaluators;
    }
    if (rules.minimumEvaluatorApprovals > 0)
    {
        result.evaluatorSeatsSufficient =
            result.evaluatorCount - recusedEvaluators >=
            rules.minimumEvaluatorApprovals;
        result.evaluatorRequirementMet =
            result.evaluatorRequirementMet && result.evaluatorSeatsSufficient &&
            approvingEvaluators >= rules.minimumEvaluatorApprovals;
    }
    else
    {
        result.evaluatorSeatsSufficient = true;
    }

    result.quorumMet =
        result.participationQuorumMet && result.evaluatorRequirementMet;

    result.approved =
        result.quorumMet && decided > 0 &&
        result.approvalRatioBps >= rules.approvalBps;

    if (!result.approved && effectiveEligible > 0 &&
        result.participatingMembers == effectiveEligible)
        result.rejected = true;

    return result;
}

}  // namespace dcms::domain
