---
title: Records, disclosures, and audit
description: Staff guide for publishing disclosures, reading the audit trail and recent activity, and reading supply, analytics, and audit reports.
section: Records and system
order: 60
---

# Records, disclosures, and audit

This page covers records that explain what happened and what the organization has told members: **Disclosures**, the **Audit** tab, the **Overview** recent activity table, and the staff reports on **Analytics**.

**Who can read this page:** ADMIN, AUDITOR. **Who can perform the actions:** ADMIN publishes disclosures; ADMIN and AUDITOR read the audit trail and reports. **Before you start:** treat audit payloads and member references as confidential; quote only what is needed for the task.

[[shot:admin-disclosures|Administration Operations tab Publish a disclosure panel with Title, Body, Effective at, and Publish disclosure|Disclosures are official member-facing notices; publishing creates a new version that takes effect at the chosen time.]]

## Publish a disclosure (ADMIN)

1. Open **Admin → Operations** and find **Publish a disclosure**.
2. Enter a **Title** (up to 200 characters).
3. Enter the **Body** (up to 20,000 characters). Plain text is shown as written; keep it factual and specific.
4. Optionally set **Effective at** (local date and time). Leave it empty to make the disclosure effective now.
5. Press **Publish disclosure**.

**What happens next:** the notice says "Disclosure published. Version N." Every active disclosure appears to members on the **Dashboard** in the **Disclosures** panel with its version, effective date, and body. Publishing again creates a new version; do not paste secrets or personal data into a disclosure.

[[shot:admin-disclosures-published|Publish a disclosure panel after publishing with the Disclosure published notice and version number|A published disclosure shows its version in the confirmation and appears on every member Dashboard.]]

[[video:admin-disclosures|Publish a member disclosure]]

**Common errors:** "Enter a title."; "Title must be 200 characters or fewer."; "Enter body text."; "Body must be 20000 characters or fewer."; "Enter a valid date and time." for an invalid effective time. If the panel does not appear, confirm you are an administrator; disclosures are admin-only.

## Read the audit trail (ADMIN, AUDITOR)

1. Open **Admin** and choose the **Audit** tab.
2. Press **Refresh** to reload the latest 100 events.
3. Read the table: **When** (UTC), **Actor** (username or "system"), **Event** (humanized event type with a short payload summary), and **Reference** (type and id).

Events are append-only: the UI offers no edit or delete. Use the reference type and id to find the related member, bounty, order, or setting. If an event payload is long it is truncated in the table (160 characters plus "..."); use the reference and other records to see details.

[[shot:admin-audit|Administration Audit tab with Refresh button and audit table showing When, Actor, Event, and Reference|The audit trail lists append-only events with actor, humanized event type, payload summary, and reference.]]

[[video:admin-audit|Read the audit trail and refresh events]]

**Common errors:** "Could not load audit trail." — reload or sign in again. Auditors have read-only access; no action buttons appear here.

## Overview recent activity (ADMIN, AUDITOR)

The **Admin → Overview** tab shows deployment statistics (**Engine**, **Database size**, **Members** active count, **Wallets**, **Ledger transactions**, **Active sessions**, **Audit events**, **Migrations applied**, **Integrity**, **Disabled features**, **Maintenance mode**) and the **Recent activity** table with **When**, **Actor**, **Event**, and **Reference**. Use it as a quick health check before deeper investigation. If **Maintenance mode** reads on, check the maintenance flag explanation in [System settings and content tools](system.html).

## Reports on Analytics (ADMIN, AUDITOR, DMC_MEMBER, EVALUATOR)

1. Open **Analytics** from **Your account**.
2. Read the public **Price index** panel (snapshot, basket, observations).
3. Staff roles also see:
   - **Supply report** — supply, issuance, and retirement figures.
   - **Analytics report** — economy activity summaries.
   - **Audit events** — the latest 50 audit events.
4. If a panel shows "Could not load this report." or "No report data available.", reload or check your session.

[[shot:admin-reports|Analytics page with Supply report, Analytics report, and Audit events panels visible to staff|Staff roles see the Supply report, Analytics report, and Audit events on Analytics.]]

## Records checklist for investigations

1. Start from the record (member, bounty, order, complaint) and note its reference id.
2. Search the **Audit** tab by actor, event, or reference. Refresh if the action was recent.
3. Read the **Overview → Recent activity** for a quick sequence of events.
4. For money questions, read **Analytics → Supply report** and the relevant **Treasury** or **Assets** table.
5. Record your findings in the relevant complaint resolution, abuse flag review, sanction note, or disclosure. Do not edit or delete records directly in the database.

## Related guide pages

- [Reviews, complaints, and sanctions](reviews.html) for recording outcomes.
- [Money, treasury, printing, and assets](money.html) for the records behind money events.
- [System settings and content tools](system.html) for settings and flags that appear in the audit trail.
- [Members and accounts](members.html) for account actions.
