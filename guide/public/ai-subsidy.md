---
title: AI subsidy
description: Claim support for verified AI costs on accepted bounty work, track claims, appeal a decision, and (for reviewers) approve or reject claims.
section: Contribute
order: 130
---

# AI subsidy

The AI subsidy recognizes part of the extra cost of using AI on accepted bounty work. Costs are recognized only when usage, official prices, and a lower-cost comparator are verified. The subsidy is the lower of the quality ceiling and 25% of the verified additional cost, paid in DC from an approved funding envelope.

**Who this is for:** members with an accepted bounty submission that has a reward grant; reviewers see the review queue; administrators and DMC members maintain the model price registry; claimants can appeal a decided claim. **Before you start:** have an accepted submission, your model usage records, and the official price list ready.

[[shot:ai-subsidy-overview|AI subsidy page with Submit a claim form, Claims table, and AI subsidy appeals panel|Submit a claim for an accepted submission; the calculated subsidy is shown after submission.]]

## Submit a claim

1. Open **AI subsidy** from **Contribute**.
2. In **Submit a claim**, choose the **Accepted submission**. If the panel says "No accepted submissions with a reward grant are available." or "No model prices are registered yet." you cannot claim yet.
3. Choose the **Model** you used and a **Lower-cost comparator** model from the registry.
4. Enter the **Usage start** and **Usage end** dates for the period you are claiming.
5. Enter **Input tokens**, **Output tokens**, **Cached input tokens**, and any **Direct tool cost, micro-USD** (1,000,000 micro-USD is $1.00).
6. Score quality: **Functionality 0-35**, **Quality 0-25**, **Understanding 0-25** on the published rubric. Only claim what the work actually earns.
7. Enter an **Evidence reference** (for example your Evidence file name or id) and an **Explanation**.
8. Press **Submit claim**.

**What happens next:** the notice reports the calculated subsidy, for example "Claim submitted. Calculated subsidy: 12.00 DC." The claim appears in **Claims** as **Submitted** until a reviewer approves or rejects it.

[[shot:ai-subsidy-claim-form|Submit a claim form with Accepted submission, Model, Lower-cost comparator, usage dates, token counts, quality scores, Evidence reference, and Explanation|Every claim compares your model with a lower-cost comparator and records official token counts.]]

[[shot:ai-subsidy-claim-result|AI subsidy Claims table after submitting with the new claim and calculated subsidy notice|The claims table shows the bounty, model, period, status, quality score, subsidy, and creation time.]]

[[video:ai-subsidy-claim|Submit an AI subsidy claim]]

**Common errors:** quality scores outside the allowed ranges are rejected; token counts and dates must be valid; the comparator must differ from the model you used. Claims without a reward grant or with no registered model prices cannot be submitted.

## Track claims

The **Claims** table lists your claims: **Bounty**, **Model** (reviewers see **Member**), **Period**, **Status**, **Quality**, **Subsidy**, and **Created**. Statuses include **Submitted**, **Under review**, **Settled**, and **Rejected**. When a claim is settled the subsidy is paid in DC; a rejected claim shows the decision note to a reviewer.

## Appeal a claim decision

1. Scroll to **AI subsidy appeals**.
2. Choose the **Claim** from the list of settled or rejected claims.
3. Enter a **Reason** of at least 20 characters and optional **Evidence** text.
4. Press **Open appeal**.

**What happens next:** "Appeal opened." The appeal appears in the table and an independent reviewer records **Upheld**, **Overturned**, or **Dismissed**. An overturned appeal may include a positive adjustment from an envelope or a negative clawback.

[[shot:ai-subsidy-appeal-form|AI subsidy appeals panel with Claim, Reason, Evidence, and Open appeal form|Appeals are available for settled or rejected claims only.]]

[[video:ai-subsidy-appeal|Appeal an AI subsidy decision]]

**Common errors:** "No decided claim is available." — there is no settled or rejected claim to appeal. "Enter at least 20 characters of reason."

## Review claims (reviewers)

Reviewers see a **Review queue** panel listing claims with status **Submitted** or **Under review**.

1. For each claim, read the model, actual cost, comparator cost, and recognized cost.
2. Choose the funding **Envelope** (shows the remaining amount), and confirm or adjust **Functionality**, **Quality**, and **Understanding**.
3. Enter a **Decision note** (required).
4. Press **Approve** to settle or **Reject**.

**What happens next:** "Claim settled for ..." or "Claim rejected." The claimant is notified. **Common errors:** "A decision note is required."; "An approved funding envelope is required." If no envelope has enough remaining, approval fails.

[[shot:ai-subsidy-review|Review queue with claim details, Envelope selector, quality scores, Decision note, Approve, and Reject|Approving a claim needs a funding envelope with enough remaining; a note is always required.]]

## Maintain model prices (administrators and DMC members)

1. Scroll to **Model pricing registry**.
2. Enter **Provider**, **Model**, **Version**, **Input price, USD per million tokens**, **Output price, USD per million tokens**, and the **Official reference** (URL or citation).
3. Press **Register model**.

**What happens next:** "Model registered." The model appears in the claim form's Model and Lower-cost comparator lists. Enter official prices only; do not invent a price. **Common error:** prices must be positive numbers; the reference should let an auditor verify the price.

## Related tasks

- [Bounties](bounties.html) for the accepted submissions that qualify.
- [Evidence](evidence.html) for storing usage records.
- [Governance](governance.html) for the funding envelopes.
- [Wallet](wallet.html) for DC balances.
- [Glossary](glossary.html) for **Envelope**, **Comparator**, **Micro-USD**, and **Clawback**.
