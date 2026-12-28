---
title: Governance
description: Read proposals and votes, follow DMC thresholds, cast a council vote, create proposals (DMC members), and record deadline suspensions (administrators).
section: Contribute
order: 140
---

# Governance

Governance is where the DevCoin Monetary Council (DMC) proposes and votes on issuance, retirement, and asset acquisition. Every member can read proposals, rationales, tallies, and votes. DMC members vote and create proposals, and both actions require MFA. Administrators record deadline suspensions here.

**Who this is for:** every signed-in member can read. Only **DMC_MEMBER** accounts see **Cast your vote** and **Create a proposal**, and both require MFA. Only administrators with MFA see the **Record suspension** form. **Before you start:** sign in. DMC members should enable MFA on [Security](security.html) first.

[[shot:governance-overview|Governance page with DMC thresholds table, Status filter, Proposals table, proposal detail, Tally, and Votes|Governance shows thresholds, proposals, rationales, tallies, and recorded votes to every member.]]

## Read proposals and thresholds

1. Open **Governance** from **Contribute**.
2. **DMC thresholds** lists **Quorum**, **Issuance threshold**, **Extraordinary threshold**, **Retirement threshold**, **DMC members**, and **Evaluators**. Thresholds are percentages shown in basis points (bps; 100 bps = 1%).
3. Use the **Status** filter to show **All statuses**, **OPEN**, **APPROVED**, **REJECTED**, **EXECUTED**, or **CANCELLED**.
4. The **Proposals** table lists **Title**, **Kind**, **Category**, **Amount**, **Status**, **Created**, and **View**. Press **View** to open a proposal.
5. Read the detail: metadata, **Rationale**, **Financial impact**, **Supply change**, **Purchasing power impact**, optional **Recipient**, **Tally** (quorum and evaluator requirements, results), and **Votes** (**Voter**, **Vote**, **Reason**, **Conflict disclosed**, **Created**).

## Cast a vote (DMC members)

1. Open an **OPEN** proposal. You must have MFA enabled; otherwise the page shows "MFA is required to vote."
2. In **Cast your vote**, choose **Vote**: **APPROVE**, **REJECT**, **ABSTAIN**, or **RECUSE**.
3. Optionally enter a **Reason** (up to 2000 characters).
4. Tick **I disclosed a conflict of interest** if that applies.
5. Press **Submit vote**.

**What happens next:** the notice says "Vote recorded." The vote appears in the **Votes** table and the tally updates. You cannot vote twice on the same proposal; the page then says "You have already voted on this proposal."

[[shot:governance-vote-form|Cast your vote panel with Vote selector, Reason, conflict of interest checkbox, and Submit vote|Council members choose APPROVE, REJECT, ABSTAIN, or RECUSE and may record a reason.]]

[[video:governance-vote|Cast a vote on a governance proposal]]

**Common errors:** "Reason must be 2000 characters or fewer."; "You have already voted on this proposal."; "MFA is required to vote." Enable MFA on [Security](security.html) before voting.

## Create a proposal (DMC members)

Only DevCoin Monetary Council members can open proposals, and the action requires MFA.

1. Scroll to **Create a proposal**.
2. Choose **Kind**: **ISSUANCE**, **ISSUANCE_ENVELOPE**, **RETIREMENT**, or **ASSET_ACQUISITION**.
3. Choose **Category**: **EDUCATIONAL_REWARD**, **PROJECT_CONTRIBUTION**, **ASSET_ACQUISITION**, **MONETARY_POLICY**, **RETIREMENT**, **EXTRAORDINARY**, or **GENESIS**. Some combinations are enforced: ASSET_ACQUISITION kind needs the ASSET_ACQUISITION category; RETIREMENT needs RETIREMENT or EXTRAORDINARY; GENESIS needs ISSUANCE.
4. Enter the **Amount** in DC.
5. For ISSUANCE and ASSET_ACQUISITION, enter the **Recipient username** (the field appears only when needed).
6. Enter a **Title** and **Rationale** (both required), plus **Financial impact**, **Supply change**, and **Purchasing power impact**.
7. Optionally set **Voting starts** (use a future time for a notice period), **Voting ends** (defaults to seven days), and **Effective at** (a future time delays execution).
8. Press **Create proposal**.

**What happens next:** "Proposal created." The proposal opens in the list and, when voting starts, DMC members can vote. A proposer or administrator can cancel an **OPEN** (or scheduled) proposal with **Cancel proposal**.

**Common errors:** "ASSET_ACQUISITION proposals require the ASSET_ACQUISITION category."; "The ASSET_ACQUISITION category is reserved for ASSET_ACQUISITION proposals."; "GENESIS issuance must use the ISSUANCE kind."; "RETIREMENT proposals require the RETIREMENT or EXTRAORDINARY category."; "Enter a title."; "Enter a rationale."; "Enter a recipient username."; "Enter an amount in DC."

[[shot:governance-proposal-form|Create a proposal panel with Kind, Category, Amount, Recipient username, Title, Rationale, impact fields, and timing fields|DMC members open proposals with rationale, financial impact, supply change, and voting windows.]]

[[video:governance-proposal|Create a governance proposal]]

## Deadline suspensions (administrators)

Administrators with MFA can extend organization, bounty, milestone, or individual deadlines. Without MFA the panel shows "MFA is required to record deadline suspensions."

1. Scroll to **Deadline suspensions**.
2. Choose **Scope**: **Organization-wide**, **Bounty**, **Bounty milestone**, or **Individual member**.
3. Enter **Member id** for an individual extension, or **Bounty or milestone id** for a project-specific extension.
4. Enter the **Original deadline** and **Revised deadline** (the revised deadline must be after the original and in the future).
5. Enter a **Reason** of at least 20 characters.
6. Press **Record suspension**.

**What happens next:** "Deadline suspension recorded." The table lists **Scope**, **Member**, **Original**, **Revised**, **Reason**, and **Authorized by**. **Common errors:** "Enter a reason of at least 20 characters."; "Enter the member id for an individual extension."; "Enter the bounty or milestone id for a project-specific extension."; "Enter the original deadline." / "Enter the revised deadline."

[[shot:governance-suspension-form|Deadline suspensions panel with Scope, Member id, Bounty or milestone id, Original deadline, Revised deadline, Reason, and Record suspension|Administrators record deadline extensions with a reason and the original and revised times.]]

## Related tasks

- [Security](security.html) to enable MFA and change your password.
- [Treasury](treasury.html) and [Assets](assets.html) for procurement and acquisition proposals.
- [AI subsidy](ai-subsidy.html) for envelopes that fund claims.
- [Glossary](glossary.html) for **Issuance**, **Retirement**, **Quorum**, **Basis points**, **Envelope**, and **DMC**.
