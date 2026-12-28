---
title: Analytics
description: Read the DevCoin Price Index snapshot, basket, and observations, plus supply, analytics, and audit reports for authorized roles.
section: Your account
order: 200
---

# Analytics

Analytics shows the DevCoin Price Index (DCPI) and related reports. It is a read-only screen: nothing here changes balances, orders, or proposals.

**Who this is for:** every signed-in member when the reports feature is enabled can read the **Price index**. The **Supply report**, **Analytics report**, and **Audit events** panels appear only for administrators, DMC members, auditors, and evaluators. **Before you start:** sign in.

[[shot:analytics-overview|Analytics page with Price index panel showing Snapshot table, Basket, and Observations|The Price index shows the latest DCPI snapshot, basket weights, and recorded observations.]]

## Read the price index

1. Open **Analytics** from **Your account**.
2. In **Price index**, read the **Snapshot** table:
   - **Observation count**, **Category count**, **Member count**
   - **Stale** — Yes means the observation window or minimum participation rules were not met
   - **Computed at**
   - **USD per DC** — the index value, for example `$0.0100`
   - **Fisher index** in basis points
   - **VWAP** and **TWAP** in DC
3. If **Stale** is Yes, an alert says the index data is stale. Treat the numbers as a diagnostic, not a promise of value.
4. Scroll to **Basket** for the weighted basket and **Observations** for the trades behind the snapshot.

If the index has not been computed yet the panel explains why instead of showing a snapshot. **Common error:** "Could not load the index." — reload; if the feature is disabled the section is missing from navigation.

## Reports for staff roles

Administrators, DMC members, auditors, and evaluators also see:

- **Supply report** — supply, issuance, retirement, and related figures.
- **Analytics report** — activity and economy summaries.
- **Audit events** — the latest recorded audit events (50 per load).

Each panel loads automatically; use the sidebar or page links to move on. If a panel says "Could not load this report." the session may have expired or the server returned an error.

[[shot:analytics-reports|Analytics page with Supply report, Analytics report, and Audit events panels visible to staff roles|Staff roles also see the Supply report, Analytics report, and Audit events panels.]]

[[video:analytics-reports|Read the price index and staff reports]]

## Related tasks

- [Governance](governance.html) for proposals that change supply or retire DC.
- [Markets](markets.html) for the trades behind observations.
- [Wallet](wallet.html) for your own balances.
- [Glossary](glossary.html) for **DCPI**, **VWAP**, **TWAP**, **Fisher index**, and **Stale**.
