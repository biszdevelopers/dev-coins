---
title: Bounties
description: Find paid work, claim a bounty, submit work and milestones, join a team, answer a defence, and use content proposals.
section: Contribute
order: 110
---

# Bounties

Bounties are paid tasks with a clear objective, deliverables, acceptance criteria, and a reward range in DC. Reviewers and administrators publish bounties; members claim them, submit work, join teams, and answer defence questions before a final decision.

**Who this is for:** every signed-in member can browse, claim, submit, and join teams. Reviewers and administrators also see **Create a bounty**, the review form, and defence controls. **Before you start:** sign in and read the bounty's acceptance criteria carefully.

[[shot:bounties-overview|Bounties page with status filter, bounty table, bounty detail, Rewards panel, and Demonstrations and defences|The Bounties page: filter by status, open a bounty, and read the full task before claiming.]]

## Browse and filter bounties

1. Open **Bounties** from **Contribute**.
2. Use the **Status** filter to show **All statuses**, **DRAFT**, **OPEN**, **CLAIMED**, **SUBMITTED**, **UNDER_REVIEW**, **ACCEPTED**, **REVISION_REQUESTED**, **REJECTED**, or **CANCELLED**.
3. The table lists **Title**, **Category**, **Difficulty**, **Status**, **Reward**, **Team**, **Deadline**, and a **View** button. The first matching bounty opens automatically.
4. Press **View** on another bounty to load its details: **Description**, **Objective**, **Deliverables**, **Acceptance criteria**, **Actions**, **Team**, **Milestones**, and **Submissions**.
5. Press **Refresh rewards** in the **Rewards** panel to refresh the rewards summary.

[[video:bounties-browse|Browse and filter bounties]]

## Claim a bounty

Claiming assigns an **OPEN** bounty to you. You cannot claim a bounty you created or review.

1. Open an **OPEN** bounty from the list.
2. Read the description, deliverables, and acceptance criteria.
3. In **Actions**, press **Claim bounty**.

**What happens next:** the notice says "Bounty claimed." The status becomes **CLAIMED** and the submission form appears for you (and teammates once joined). If a registration deadline has passed, claiming is rejected by the server.

[[shot:bounties-claim-form|Bounty detail with the Claim bounty button in the Actions panel|Press Claim bounty on an OPEN bounty to assign it to yourself.]]

**Common errors:** the claim button is missing when the bounty is not OPEN, or when you created it, or when you are the assigned reviewer. "Bounty claimed" failing usually means someone else claimed it first or the registration deadline passed; pick another bounty.

## Submit work and milestones

1. Open a bounty you claimed (status **CLAIMED** or **REVISION_REQUESTED**).
2. In **Actions**, fill in **Submission** with what you delivered, links, and how to verify it. If you have evidence files, upload them under [Evidence](evidence.html) first and reference them.
3. Optionally choose a **Milestone** if the bounty has milestones and this work completes one. Leave **Final submission (no milestone)** for the whole bounty.
4. Press **Submit work**.

**What happens next:** the notice says "Work submitted." The submission appears under **Submissions** with status **SUBMITTED** and the bounty moves into review. A reviewer records **ACCEPTED**, **REVISION_REQUESTED**, or **REJECTED**, with scores and comments. If revision is requested, you can submit again.

[[shot:bounties-submit-work|Submit work form with Submission text area, Milestone selector, and Submit work button|Describe what you delivered and pick a milestone if the work completes one.]]

[[video:bounties-claim-submit|Claim a bounty and submit work]]

**Common errors:** "Enter submission content."; "Submission content must be 20000 characters or fewer." You only see the form while the bounty is CLAIMED or REVISION_REQUESTED and you are the claimant (or a joined team member). Milestone amounts and deadlines are shown in the **Milestones** panel.

## Work with a team

Bounties with **Max team size** above 1 allow a team. The team panel shows seats filled, **Shares total** in basis points (bps), allocation consent, and each member's role, share, status, and consent.

**Join a team (member):**

1. Open a claimed bounty with free seats.
2. Press **Request to join**.
3. Wait for the leader to approve. The panel shows "Your join request is pending leader approval."
4. After approval, press **Accept allocation** to consent to your share. Until you accept, the team allocation is marked pending consent.
5. Press **Leave team** to leave (the leader cannot leave while the team is active).

**What happens next:** "Join request sent.", "Allocation accepted.", or "You left the team." Payouts are split by the accepted shares.

**Manage a team (leader):**

1. In **Team**, press **Approve** or **Reject** next to each pending request.
2. To change shares, enter each active member's share in basis points under **Set exact shares** (0 to 10000). The shares must total exactly 10000 (100%).
3. Press **Save shares**.

**What happens next:** "Shares updated. Changed members must consent again." Each changed member must press **Accept allocation** again.

[[shot:bounties-team-panel|Team panel with seats, shares total, member table, Request to join, and Set exact shares|Team shares are recorded in basis points and must total exactly 10000.]]

[[video:bounties-team|Join a team and set shares]]

**Common errors:** "Shares must be whole numbers from 0 to 10000."; "Shares must total exactly 10000 basis points." Joining fails when the bounty is not CLAIMED or REVISION_REQUESTED, the team is full, or you already joined.

## Answer a defence

A reviewer can schedule a defence within five days of a submission. The **Demonstrations and defences** panel lists each defence with its mode, time, status, understanding score, and questions. You may answer or decline.

1. Open **Bounties** and scroll to **Demonstrations and defences**.
2. Find your defence. Under each question, press **Answer**.
3. Type your answer in the prompt and confirm.
4. To refuse the defence, press **Decline defence** and confirm.

**What happens next:** "Answer recorded." or "Defence declined." The reviewer records a score (0-100) and an outcome note, which feeds the final submission decision. Declining is treated as not completing the defence.

[[shot:bounties-defence-panel|Demonstrations and defences panel showing a scheduled defence with questions, Answer, and Decline defence|Questions appear under your defence; each answer is recorded against that question.]]

[[video:bounties-defence|Answer a defence question]]

**Common errors:** "Your answer" cannot be empty. The **Answer** button only appears for the participant while the defence is **SCHEDULED**; once completed it is read-only.

## Reviewer tasks (reviewers and administrators)

Reviewers and administrators see extra controls on the same page.

### Create a bounty

1. In **Create a bounty**, fill **Title**, **Category** (for example EDUCATION, TOOLING, RESEARCH), **Difficulty** (**INTRO**, **STANDARD**, **ADVANCED**, **EXPERT**), **Minimum reward**, **Maximum reward** (at least the minimum), **Max team size** (1-8), optional **Deadline** and **Registration deadline**, **Description**, **Objective**, **Deliverables**, **Acceptance criteria**, optional **Reviewer username**, and optional **Envelope proposal ID**.
2. Optionally add milestones: set **Milestone N title**, **Milestone N amount**, **Milestone N deadline**, and press **Add milestone** for more (up to 20). Milestone amounts may not exceed the maximum reward.
3. Press **Create bounty**.

**What happens next:** "Bounty created." The bounty appears in the list (status DRAFT/OPEN according to server rules). **Common errors:** "Maximum reward must be at least the minimum reward."; "Max team size must be a whole number from 1 to 8."; "Milestone amounts may not exceed the maximum reward."; "Enter a title for milestone N."

### Review a submission

1. Open a bounty you are assigned to review.
2. Under **Submissions**, use the **Review a submission** form.
3. Choose the **Submission**, the **Decision** (**ACCEPTED**, **REVISION_REQUESTED**, **REJECTED**), and complete every rubric criterion score (0-100) or the legacy **Scores** JSON and **Total score**.
4. Add **Comments**. For a final acceptance enter the **Reward amount** (required for a final acceptance; milestone submissions pay the milestone amount instead).
5. Press **Submit review**.

**What happens next:** "Review submitted." The submission status updates, payout is recorded for acceptance, and the member is notified. **Common errors:** "Select a submission."; "Enter a score for every rubric criterion."; "Rubric scores must be whole numbers from 0 to 100."; "Enter a total score."; "Scores must be valid JSON." / "Scores must be a JSON object."

[[shot:bounties-review-form|Review a submission form with submission selector, decision, rubric scores, comments, and reward amount|Reviewers score each rubric criterion, record comments, and enter the reward for a final acceptance.]]

### Schedule a defence and save verification

1. In **Demonstrations and defences**, enter the **Submission id**, **Scheduled at** (local date and time), **Mode** (**In person**, **Remote**, **Asynchronous**), and **Notes**. Press **Schedule defence**.
2. In the verification form, enter the same **Submission id** and fill **Manual test record**, **Acceptance checklist**, **Source inspection**, **Benchmark evidence**, **Reproducibility record**, and **Isolated execution** (write "manual-only" when no isolated runner is available). Press **Save verification**.
3. On a scheduled defence, press **Ask question** to add a question (at least 10 characters) and **Record outcome** to enter the understanding score (0-100) and outcome note.

**Common errors:** "Enter a submission id."; "Enter a scheduled time."; "Question for the participant" must be at least 10 characters.

## Content proposals

When content proposals are enabled, the **Content proposals** panel lets any member propose original cards, artwork, educational entries, campaign chapters, scenarios, mechanics, cosmetics, challenges, or balance changes.

1. Choose **Kind**, enter a **Title**, **Description** (at least 20 characters), optional **License** and **Attribution**.
2. Press **Submit proposal**.
3. Reviewers and administrators see **Accept** and **Reject** on **PROPOSED** proposals. **Accept** asks for minimum and maximum reward in DC and opens a content bounty; **Reject** asks for a reason of at least 10 characters.

**Common errors:** "Enter a title."; "Describe the proposal in at least 20 characters."; "Enter a valid reward range."

[[shot:bounties-content-proposal|Content proposals panel with Kind, Title, Description, License, Attribution, and Submit proposal|Propose original content; accepted proposals become open content bounties.]]

## Related tasks

- [Evidence](evidence.html) for uploading proof to reference in a submission.
- [AI subsidy](ai-subsidy.html) for claims on accepted submissions that used AI.
- [Wallet](wallet.html) for XP and DC balances.
- [Governance](governance.html) for the envelopes that fund bounties.
- [Statuses](statuses.html) for status labels such as REVISION_REQUESTED and AWAITING_DEFENCE.
