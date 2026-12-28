---
title: Wallet
description: Read your DC and XP balances, convert DC to XP with a locked quote, review XP history, and find the Send DC form.
section: Money
order: 50
---

# Wallet

The Wallet page is the detailed view of your money and progress points. DC pays for physical goods and services; earned XP funds randomized Archive pulls; deterministic-use XP funds direct purchases and crafting; verified experience records learning and cannot be spent.

**Who this is for:** every signed-in member. XP sections are hidden if an administrator disabled the profiles feature. **Before you start:** sign in.

[[shot:wallet-overview|Wallet page showing available DC balance, XP balance table, Convert DC to XP form, and XP history|The Wallet page: DC balance, XP resources, conversion form, and XP history.]]

## Check your balances

1. Open **Wallet** from the **Money** group.
2. Read **Available balance** for your total DC.
3. In the **Balances** table, read each row: **Earned XP**, **Deterministic-use XP**, **Total spendable XP**, **Pull-eligible earned XP**, **Verified experience**, **Verified level**, **Next level at**, **Archive Fragments**, **Selection vouchers**, **Ordinary pulls completed**, and **Current conversion rate**.
4. Press **Refresh** in **XP history** to reload the latest figures.

XP never converts back to DC or cash, and randomized Archive pulls never consume deterministic-use XP.

## Send DC to another member

The transfer form is on the [Dashboard](dashboard.html#send-dc-to-another-member). The same form is shown here for convenience on wide screens; the steps and fields are identical.

1. Go to the **Send DC** panel.
2. Enter **Recipient username**, **Amount**, and an optional **Description**.
3. Press **Send DC**.

**What happens next:** you see "Sent ... to .... Transaction ID: ..." and balances refresh. Keep the transaction ID for any complaint or support question.

[[shot:wallet-send-dc-form|Send DC panel with Recipient username, Amount, Description, and Send DC button|Enter the recipient username and DC amount; the description is optional.]]

[[shot:wallet-send-dc-result|Send DC panel after a successful transfer showing the confirmation and transaction ID|The confirmation names the amount, recipient, and transaction ID.]]

[[video:wallet-send-dc|Send DC from the Dashboard or Wallet]]

## Convert DC to XP

Conversion is one way. DC moves to the Club Treasury and you receive deterministic-use XP at the published rate. The conversion is final once you confirm.

1. In **Convert DC to XP**, enter a whole **DC amount** (for example `25`, not `25.50`).
2. Press **Get quote**. DCMS shows a quote table with **Conversion rate**, **DC spent**, **XP received**, and **Deterministic-use XP after**.
3. Check the numbers. Press **Confirm conversion** to accept, or change the amount and press **Get quote** again to get a fresh quote.
4. After confirming, wait for the success notice.

**What happens next:** the notice reads "Converted 25.00 DC to N deterministic-use XP." Balances and XP history refresh. The quote is final; there is no reverse conversion.

[[shot:wallet-convert-quote|Conversion quote table with rate, DC spent, XP received, Deterministic-use XP after, and Confirm conversion button|A quote locks the rate until you confirm or request a new quote.]]

[[shot:wallet-convert-result|Wallet page after confirming a conversion with the success notice and updated balances|After confirmation the DC balance drops, deterministic-use XP rises, and history shows the entry.]]

[[video:wallet-xp-conversion|Convert DC to XP using a quote]]

**Common errors:**

- "Enter an amount in DC." or "Amount must be greater than zero." — enter a positive amount.
- "Enter a whole DC amount, for example 25." — conversions accept whole DC only.
- "Get a new quote before confirming." — the rate changed while the quote was open. The quote is cleared; enter the amount and press **Get quote** again.
- "No XP would be produced by this conversion." — the amount at the current rate yields zero XP; try a larger whole amount.
- Insufficient DC: the server message says so; lower the amount.

## Read XP history

The **XP history** table lists the latest 30 entries with **Date**, **Type**, **Description**, **Earned XP**, and **Deterministic XP**. Positive numbers were awarded; negative numbers are expenditures. If there is no activity it says "No XP activity yet." Press **Refresh** to update.

## Related tasks

- [Dashboard](dashboard.html) for recent DC wallet transactions.
- [Archive](archive.html) to spend earned XP on pulls.
- [Bounty work](bounties.html) and [Atlas](atlas.html) to earn XP.
- [Glossary](glossary.html) for **DC**, **XP**, and **Deterministic-use XP**.
