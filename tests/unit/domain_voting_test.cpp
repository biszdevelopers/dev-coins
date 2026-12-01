#include <gtest/gtest.h>

#include "domain/governance/Voting.h"

#include <stdexcept>
#include <string>
#include <vector>

namespace {

using dcms::domain::CastVote;
using dcms::domain::EligibleVoter;
using dcms::domain::VoteChoice;
using dcms::domain::VotingResult;
using dcms::domain::VotingRules;

std::vector<EligibleVoter> sevenSeatDmc()
{
    return {
        {"m1", true, false},
        {"m2", true, false},
        {"m3", true, false},
        {"m4", true, false},
        {"m5", true, false},
        {"e1", true, true},
        {"e2", true, true},
    };
}

std::vector<EligibleVoter> sixSeatDmc()
{
    return {
        {"m1", true, false},
        {"m2", true, false},
        {"m3", true, false},
        {"m4", true, false},
        {"e1", true, true},
        {"e2", true, true},
    };
}

CastVote vote(const std::string& voterId, VoteChoice choice)
{
    return {voterId, choice};
}

VotingResult evaluate(const std::vector<EligibleVoter>& voters,
                      const std::vector<CastVote>& votes,
                      const VotingRules& rules = VotingRules{})
{
    return dcms::domain::evaluateVotes(voters, votes, rules);
}

}  // namespace

TEST(VotingTest, OrdinaryMajorityWithQuorumAndEvaluatorApproves)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
        vote("m3", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.eligibleDmcMembers, 7);
    EXPECT_EQ(result.recusedMembers, 0);
    EXPECT_EQ(result.participatingMembers, 4);
    EXPECT_EQ(result.approvals, 2);
    EXPECT_EQ(result.rejections, 1);
    EXPECT_EQ(result.abstentions, 1);
    EXPECT_EQ(result.participatingEvaluators, 1);
    EXPECT_EQ(result.evaluatorCount, 2);
    EXPECT_EQ(result.approvalRatioBps, 6666);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.evaluatorRequirementMet);
    EXPECT_TRUE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, TooFewParticipantsFailQuorum)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 3);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_TRUE(result.evaluatorRequirementMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, MissingParticipatingEvaluatorBlocksApproval)
{
    const std::vector<CastVote> votes{
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
        vote("m4", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_TRUE(result.participationQuorumMet);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_EQ(result.participatingEvaluators, 0);
    EXPECT_FALSE(result.evaluatorRequirementMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, AbstentionsCountTowardQuorum)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Abstain),
        vote("m4", VoteChoice::Abstain),
        vote("m5", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 6);
    EXPECT_EQ(result.abstentions, 3);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.approved);
}

TEST(VotingTest, AbstentionsAreExcludedFromApprovalRatio)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
        vote("m3", VoteChoice::Reject),
        vote("m4", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 5);
    EXPECT_EQ(result.approvals, 2);
    EXPECT_EQ(result.rejections, 2);
    EXPECT_EQ(result.abstentions, 1);
    EXPECT_EQ(result.approvalRatioBps, 5000);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, DoesNotRejectWhileMembersHaveNotParticipated)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
        vote("m3", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 4);
    EXPECT_EQ(result.approvalRatioBps, 5000);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, RejectsOnlyAfterEveryEffectiveMemberParticipated)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("e2", VoteChoice::Abstain),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
        vote("m4", VoteChoice::Reject),
        vote("m5", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sevenSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 7);
    EXPECT_EQ(result.approvalRatioBps, 5000);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_FALSE(result.approved);
    EXPECT_TRUE(result.rejected);
}

TEST(VotingTest, RecusalShrinksTheQuorumBase)
{
    const std::vector<CastVote> votes{
        vote("m1", VoteChoice::Recuse),
        vote("e1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes);

    EXPECT_EQ(result.eligibleDmcMembers, 6);
    EXPECT_EQ(result.recusedMembers, 1);
    EXPECT_EQ(result.participatingMembers, 3);
    EXPECT_EQ(result.abstentions, 0);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.evaluatorRequirementMet);
    EXPECT_TRUE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, ThreeOfSixParticipantsWithoutRecusalFailQuorum)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes);

    EXPECT_EQ(result.participatingMembers, 3);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, BothEvaluatorsRecusedFailsEvaluatorRequirement)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Recuse),
        vote("e2", VoteChoice::Recuse),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Approve),
        vote("m4", VoteChoice::Approve),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes);

    EXPECT_EQ(result.recusedMembers, 2);
    EXPECT_EQ(result.participatingMembers, 4);
    EXPECT_EQ(result.participatingEvaluators, 0);
    EXPECT_FALSE(result.evaluatorRequirementMet);
    EXPECT_FALSE(result.approved);
    EXPECT_TRUE(result.rejected);
}

TEST(VotingTest, TwoOfThreeVotesMeet6666BasisPoints)
{
    VotingRules rules;
    rules.approvalBps = 6666;

    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
        vote("m3", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes, rules);

    EXPECT_EQ(result.approvalRatioBps, 6666);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.approved);
}

TEST(VotingTest, TwoOfThreeVotesFallShortOf6667BasisPoints)
{
    VotingRules rules;
    rules.approvalBps = 6667;

    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Reject),
        vote("m3", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes, rules);

    EXPECT_EQ(result.approvalRatioBps, 6666);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_FALSE(result.approved);
}

TEST(VotingTest, RequireAllEvaluatorsApprovalPassesWhenBothApprove)
{
    VotingRules rules;
    rules.requireAllEvaluatorsApproval = true;

    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("e2", VoteChoice::Approve),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
        vote("m4", VoteChoice::Abstain),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes, rules);

    EXPECT_EQ(result.evaluatorCount, 2);
    EXPECT_EQ(result.participatingEvaluators, 2);
    EXPECT_TRUE(result.evaluatorRequirementMet);
    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.approved);
}

TEST(VotingTest, RequireAllEvaluatorsApprovalFailsWhenOneDoesNotApprove)
{
    VotingRules rules;
    rules.requireAllEvaluatorsApproval = true;

    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("e2", VoteChoice::Abstain),
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Reject),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes, rules);

    EXPECT_EQ(result.participatingEvaluators, 2);
    EXPECT_FALSE(result.evaluatorRequirementMet);
    EXPECT_TRUE(result.participationQuorumMet);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, DuplicateVoteFromEligibleMemberThrows)
{
    const std::vector<CastVote> votes{
        vote("e1", VoteChoice::Approve),
        vote("e1", VoteChoice::Reject),
    };

    EXPECT_THROW(evaluate(sevenSeatDmc(), votes), std::invalid_argument);
}

TEST(VotingTest, NonDmcVotesAndDuplicatesAreIgnored)
{
    std::vector<EligibleVoter> voters = sixSeatDmc();
    voters.push_back({"outsider", false, true});

    const std::vector<CastVote> votes{
        vote("outsider", VoteChoice::Approve),
        vote("outsider", VoteChoice::Reject),
        vote("m1", VoteChoice::Approve),
    };

    const VotingResult result = evaluate(voters, votes);

    EXPECT_EQ(result.eligibleDmcMembers, 6);
    EXPECT_EQ(result.evaluatorCount, 2);
    EXPECT_EQ(result.participatingMembers, 1);
    EXPECT_EQ(result.approvals, 1);
    EXPECT_EQ(result.rejections, 0);
    EXPECT_EQ(result.participatingEvaluators, 0);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_FALSE(result.approved);
}

TEST(VotingTest, EvaluatorRequirementCanBeDisabled)
{
    VotingRules rules;
    rules.requireEvaluatorForQuorum = false;

    const std::vector<CastVote> votes{
        vote("m1", VoteChoice::Approve),
        vote("m2", VoteChoice::Approve),
        vote("m3", VoteChoice::Approve),
        vote("m4", VoteChoice::Approve),
    };

    const VotingResult result = evaluate(sixSeatDmc(), votes, rules);

    EXPECT_TRUE(result.quorumMet);
    EXPECT_TRUE(result.evaluatorRequirementMet);
    EXPECT_TRUE(result.approved);
}

TEST(VotingTest, EmptyElectorateIsNeitherApprovedNorRejected)
{
    const VotingResult result = evaluate({}, {});

    EXPECT_EQ(result.eligibleDmcMembers, 0);
    EXPECT_EQ(result.participatingMembers, 0);
    EXPECT_FALSE(result.quorumMet);
    EXPECT_FALSE(result.evaluatorRequirementMet);
    EXPECT_FALSE(result.approved);
    EXPECT_FALSE(result.rejected);
}

TEST(VotingTest, QuorumThresholdOutsideOneTo10000Throws)
{
    VotingRules rules;

    rules.quorumBps = 0;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);

    rules.quorumBps = -1;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);

    rules.quorumBps = 10001;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);
}

TEST(VotingTest, ApprovalThresholdOutsideOneTo10000Throws)
{
    VotingRules rules;

    rules.approvalBps = 0;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);

    rules.approvalBps = -1;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);

    rules.approvalBps = 10001;
    EXPECT_THROW(evaluate(sevenSeatDmc(), {}, rules), std::invalid_argument);
}
