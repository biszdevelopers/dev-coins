---
title: Reviews, complaints, and sanctions
description: Staff guide for complaints, sanctions and appeals, abuse flags, evidence review, bounty review and defences, AI subsidy review and appeals, service disputes, and mastery awards.
section: Review
order: 40
---

# Reviews, complaints, and sanctions

This page covers the staff review workflows spread across several screens: complaints and abuse flags on **Admin → Operations**, sanctions on **Admin → Operations**, evidence review on **Evidence**, bounty review and defences on **Bounties**, AI subsidy review on **AI subsidy**, service dispute resolution on **Services**, and mastery awards on **Profile**.

**Who can read this page:** ADMIN, EVALUATOR, AUDITOR, BOUNTY_REVIEWER, MODERATOR, APPEAL_REVIEWER. **Who can do what:** the app enforces each action by role — for example, only ADMIN resolves complaints, approves sanctions, and runs abuse scans; only ADMIN/AUDITOR review evidence; BOUNTY_REVIEWER/ADMIN review bounties and defences; ADMIN/EVALUATOR resolve service disputes; ADMIN awards mastery. **Before you start:** read the record and its evidence before acting, and write factual notes of at least the required length.

[[shot:admin-complaints|Administration Operations tab Complaints panel with complaint table, Select button, and complaint detail|Select a complaint to read it; administrators record a resolution, while other staff roles have read-only access.]]

## Complaints (ADMIN resolves; staff read)

1. Open **Admin → Operations** and find **Complaints**.
2. The table lists **Subject**, **Member**, **Status**, **Created**, **Resolved**, and a **Select** button. The first complaint opens automatically.
3. Press **Select** to read a complaint: subject, status, created and resolved times, body, and any existing **Resolution**.
4. If you are an administrator and the complaint is **OPEN**, fill **Resolution** and press **Resolve complaint**.

**What happens next:** "Complaint resolved." The complaint status becomes resolved and the resolution is shown to staff and the complainant on request. Non-administrators see "An administrator must resolve this complaint." and no form. **Common errors:** "Select a complaint." / "Enter a resolution." (the resolution must be filled and is limited to 5000 characters). "Could not load complaints." means reload or sign in again.

[[shot:admin-complaints-resolve|Open complaint detail with Resolution text area and Resolve complaint button for an administrator|Only administrators can resolve an open complaint; include the outcome and any follow-up in the resolution field.]]

[[video:admin-complaints|Read and resolve a member complaint]]

## Sanctions and appeals (ADMIN)

The **Sanctions** panel appears in **Admin → Operations** when the sanctions feature is enabled. Sanctions are proposed with evidence, approved by an administrator (with MFA), and can be appealed by the member within seven days.

### Propose a sanction

1. In **Sanctions**, enter the member's **Username** (it must be loaded in the member directory).
2. Choose **Kind**: **Warning**, **Restriction**, or **Suspension**.
3. Enter a **Reason** (at least 20 characters) and **Evidence** (text).
4. Enter **Duration in minutes** (default 10080, which is seven days).
5. Press **Propose sanction**.

**What happens next:** "Sanction proposed." The sanction appears in the table with status **Proposed** and waits for a separate administrator to approve or reject it.

[[shot:admin-sanctions-propose|Sanctions panel with Username, Kind, Reason, Evidence, Duration in minutes, and Propose sanction|Propose a warning, restriction, or suspension with a reason of at least 20 characters and supporting evidence.]]

### Approve, reject, or decide an appeal

- On a **Proposed** sanction, press **Approve** to activate it (note: "Approved after reviewing the evidence."), or press **Reject** and give a rejection reason. **What happens next:** "Sanction activated." or "Sanction proposal rejected."
- On an **Appealed** sanction, press **Uphold** or **Overturn** and enter a decision note (at least 3 characters). **What happens next:** "Appeal upheld." or "Appeal overturned."
- The table shows **Member**, **Kind**, **Status**, **Reason**, **Ends**, and **Actions**; actions only appear for the statuses that allow them.

[[shot:admin-sanctions|Sanctions table with Member, Kind, Status, Reason, Ends, and Approve/Reject or Uphold/Overturn actions|Proposed sanctions need a second administrator's decision; appealed sanctions show Uphold and Overturn.]]

[[video:admin-sanctions|Propose, approve, and decide a sanction appeal]]

**Common errors:** "Enter a username."; "Enter at least 20 characters of reason."; "No member with that username is loaded." The rejection or appeal note must be at least 3 characters; submitting an empty prompt cancels the action. Members appeal from **Security → Sanctions**.

## Abuse review flags (ADMIN runs scans; staff review)

Automated abuse signals are review leads, not findings of guilt. Duplicate evidence hashes, circular transfers, and rapid card resales are checked by the worker.

1. Open **Admin → Operations** and find **Abuse review**.
2. Administrators can press **Run scan now**. **What happens next:** "Scan complete: N new flags." and the list reloads.
3. The table lists **Kind**, **Severity**, **Subject**, **Details**, **Status**, **Created**, and **Actions**.
4. On an **OPEN** flag press **Mark reviewed** and enter a review note (at least 10 characters), or press **Dismiss** and give a reason (at least 10 characters).
5. Investigate before dismissing: use the audit trail, complaints, and the linked records.

**What happens next:** "Flag marked reviewed." or "Flag dismissed." **Common errors:** "Review note (at least 10 characters)" / "Reason for dismissing the flag" is rejected when shorter than 10 characters. Entering nothing cancels. "Could not load review flags." means reload.

[[shot:admin-abuse-flags|Abuse review panel with Run scan now, flags table, Mark reviewed, and Dismiss actions|Flags are leads for review; record a note of at least 10 characters when marking reviewed or dismissing.]]

[[video:admin-abuse-review|Run an abuse scan and review flags]]

## Evidence review (ADMIN, AUDITOR)

1. Open **Evidence** from **Contribute** and scroll to **Evidence review**.
2. The **Evidence** selector lists files with status **Quarantined**.
3. Choose the file, choose **Decision** (**Verified**, **Insufficient**, **Irrelevant**, **Disputed**, **Rejected**, **Clarification required**), and enter a **Reason** (required unless the decision is **Verified**).
4. Press **Record review**.

**What happens next:** "Evidence review recorded." The uploader sees the decision and the file can be used where verification is required (for example, a profile picture). **Common errors:** "Select an evidence record."; "Enter a reason for this decision." A clean scan is not a review decision; you still need to record one.

[[shot:admin-evidence-review|Evidence review panel with Evidence selector, Decision selector, Reason field, and Record review button|Quarantined uploads stay unavailable until a reviewer records a decision and reason.]]

[[video:admin-evidence-review|Review quarantined evidence]]

## Bounty review and defences (ADMIN, BOUNTY_REVIEWER)

1. Open **Bounties** and select the bounty from the list.
2. Under **Submissions**, use **Review a submission**: choose the **Submission** (not your own), **Decision** (**ACCEPTED**, **REVISION_REQUESTED**, **REJECTED**), complete every rubric score (0-100) or the legacy **Scores** JSON and **Total score**, add **Comments**, and enter **Reward amount** for a final acceptance. Press **Submit review**.
3. In **Demonstrations and defences**, schedule a defence: **Submission id**, **Scheduled at**, **Mode** (**In person**, **Remote**, **Asynchronous**), **Notes**, then **Schedule defence**.
4. On a scheduled defence, press **Ask question** (at least 10 characters), and after the participant answers press **Record outcome** with an understanding score 0-100 and an outcome note.
5. Save the verification record with **Submission id**, **Manual test record**, **Acceptance checklist**, **Source inspection**, **Benchmark evidence**, **Reproducibility record**, **Isolated execution**, then **Save verification**.

**What happens next:** "Review submitted.", "Defence scheduled.", "Question added.", "Defence outcome recorded.", or "Verification record saved." Rewards pay on acceptance, split by accepted team shares; milestone submissions pay the milestone amount. **Common errors:** "Select a submission."; "Enter a score for every rubric criterion."; "Rubric scores must be whole numbers from 0 to 100."; "Enter a total score."; "Enter a submission id."; "Enter a scheduled time."

[[shot:admin-bounty-review|Bounties page Review a submission form with rubric scores, decision, comments, and reward amount|Reviewers score every rubric criterion and explain the decision; final acceptance requires a reward amount unless a milestone pays it.]]

[[shot:admin-bounty-defence|Bounties page Demonstrations and defences panel with Ask question and Record outcome|Schedule defences within five days, ask questions, and record the understanding score and outcome.]]

[[video:admin-bounty-review|Review a bounty submission and record a defence]]

## AI subsidy review and appeals (reviewers, ADMIN)

1. Open **AI subsidy**. In **Review queue**, each claim with status **Submitted** or **Under review** shows the model, actual cost, comparator cost, and recognized cost.
2. Choose a funding **Envelope** (remaining amount shown), confirm or adjust **Functionality**, **Quality**, and **Understanding**, enter a **Decision note**, then press **Approve** or **Reject**.
3. For appeals, scroll to **AI subsidy appeals**. Reviewers see a decision form: **Appeal**, **Decision** (**Upheld**, **Overturned**, **Dismissed**), **Note**, **Adjustment in minor units** (negative for a clawback), **Envelope id** (required for a positive adjustment), then **Record appeal decision**.

**What happens next:** "Claim settled for ..." / "Claim rejected." / "Appeal decision recorded." **Common errors:** "A decision note is required."; "An approved funding envelope is required."; "Select an appeal and record a note."; a positive adjustment without an envelope is refused by the server. Members with a personal financial interest in a claim should not review it.

[[shot:admin-subsidy-review|AI subsidy Review queue showing claim costs, Envelope selector, quality scores, Decision note, and Approve/Reject|Approving a claim needs an envelope with enough remaining; record a factual decision note.]]

## Service disputes (ADMIN, EVALUATOR)

Open **Services** and find a **Disputed** order under **Orders**. Staff see **Release** (confirm **Release payment**) and **Refund** (confirm **Refund buyer**). **What happens next:** "Release recorded." or "Refund recorded." Only release when the completion conditions in the listing are met; otherwise refund the buyer.

## Mastery awards (ADMIN)

Open **Profile**. In the **Award mastery** panel choose **Member**, **Track**, **Stage** (1 - Explorer through 5 - Fellow), enter **Evidence** (at least 20 characters), and press **Award stage**. **What happens next:** "Mastery stage recorded." The member is notified and the award is audited. **Common errors:** "Select a member."; "Enter at least 20 characters of evidence."

[[shot:admin-mastery-award|Profile page Award mastery panel with Member, Track, Stage, Evidence, and Award stage|Mastery stages are verified credentials awarded after reviewing evidence.]]

## Related guide pages

- [Members and accounts](members.html) for looking up the member behind a record.
- [Records, disclosures, and audit](records.html) for the audit trail and disclosures.
- [Roles and permissions](roles.html) for which roles perform each review.
