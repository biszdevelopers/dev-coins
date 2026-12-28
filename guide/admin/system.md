---
title: System settings and content tools
description: Staff guide for the Admin Overview, feature flags, maintenance mode, organization settings (thresholds, budget, index, XP rate), deadline suspensions, Build Lab and Atlas authoring, and AI model pricing.
section: Records and system
order: 70
---

# System settings and content tools

This page covers the control plane: **Admin → Overview**, **Features** (feature flags and maintenance mode), **Settings** (organization thresholds, budget, index, and XP rate), plus staff content tools that live on other screens (deadline suspensions, Build Lab authoring, Atlas authoring, AI model pricing).

**Who can read this page:** ADMIN, AUDITOR. **Who can change things:** ADMIN, and any change that says "requires MFA" or "require a verified second factor" also needs a verified second factor. AUDITOR has read-only access to Overview, Features, Settings, and Audit; Save and toggle controls are disabled. **Before you start:** enable MFA on **Security**, and know why the change is needed — most changes ask for a reason that is written to the audit trail.

[[shot:admin-features|Administration Features tab grouped by category with feature tables showing Feature, Enabled checkbox, and Scope|Feature flags are grouped by category; toggling one asks for a reason and is recorded in the audit trail.]]

## Overview (ADMIN, AUDITOR)

Open **Admin → Overview** to read deployment statistics and **Recent activity**. Key fields: **Engine**, **Database size**, **Members (N active)**, **Wallets**, **Ledger transactions**, **Active sessions**, **Audit events**, **Migrations applied**, **Integrity**, **Disabled features**, and **Maintenance mode** (on/off). This tab is read-only. Use [Records, disclosures, and audit](records.html) for how to read the activity table.

## Feature flags (ADMIN toggles; AUDITOR reads)

1. Open **Admin → Features**.
2. Features are grouped by category in tables with **Feature**, **Enabled**, and **Scope**. Each feature shows its label, description, required marker, and the last change (who, when, reason).
3. Tick or untick the **Enabled** checkbox for a feature.
4. Enter a reason when prompted ("Reason for enabling/disabling <label> (recorded in the audit trail)"). Entering an empty reason is allowed by the dialog but a clear reason is strongly preferred because it is kept in the audit trail.
5. Confirm. The list reloads with the new state and "Last changed by ... at ...: reason".

**What happens next:** "Feature enabled." or "Feature disabled." Navigation entries and actions appear or disappear for members immediately after a refresh. Required features show "Required feature; cannot be disabled." and their checkbox is disabled. Auditors see "Auditors have read-only access to feature state."

[[shot:admin-feature-toggle|Features tab with a feature checkbox and Last changed by line|Each feature shows its scope, state, and last change; toggles require a reason for the audit trail.]]

[[video:admin-feature-flags|Enable and disable a feature flag]]

**Common errors:** the server rejects disabling a required feature or a flag without a valid reason; the checkbox reverts and the notice explains why. If a member cannot find a screen, check the matching feature flag here first.

## Maintenance mode (ADMIN)

Maintenance mode is a feature flag named for operations. When it is on, the Overview row **Maintenance mode** reads "on" and members see the maintenance state instead of normal work.

1. Open **Admin → Features**.
2. Find the maintenance mode feature (Scope column shows "operational").
3. Tick it to turn maintenance mode on, enter a reason such as the change window or incident reference, and confirm.
4. When the work is finished, untick it, give a reason, and confirm.

**What happens next:** members are blocked from normal actions while it is on. Turn it off as soon as the work completes; leaving it on locks members out. **Common errors:** the audit trail records both the enable and disable events with your reason; check the Overview **Maintenance mode** value after changing it.

[[shot:admin-maintenance|Admin Overview showing Maintenance mode on and the feature list with the maintenance flag|Maintenance mode is visible on Overview and controlled from the Features tab.]]

[[video:admin-maintenance|Turn maintenance mode on and off safely]]

## Organization settings (ADMIN; AUDITOR reads)

Open **Admin → Settings**. The panel notes "Changes are audited and require a verified second factor." Fields:

| Field | Meaning |
|---|---|
| **Procurement budget (USD cents)** | Total USD procurement budget expressed in cents (for example 50000 = $500.00) |
| **Index window (days)** | Days of observations included in the DCPI snapshot |
| **Index minimum trades** | Minimum trades before an index snapshot is valid |
| **Index minimum categories** | Minimum market categories represented |
| **Index minimum members** | Minimum distinct members trading |
| **Quorum (bps)** | Participation quorum for votes, in basis points (100 bps = 1%) |
| **Issuance threshold (bps)** | Approval threshold for issuance proposals |
| **Extraordinary threshold (bps)** | Threshold for extraordinary proposals |
| **Retirement threshold (bps)** | Threshold for retirement proposals |
| **XP rate (milli)** | Rate used for DC-to-XP quotes, in thousandths |

Change the fields you need, then press **Save settings**. **What happens next:** the notice says "Settings saved." and the change is recorded in the audit trail. Auditors see the fields but **Save settings** is disabled. **Common errors:** negative or invalid numbers are rejected by the server or browser minimum; a missing second factor is rejected with an MFA message — verify your authenticator and try again.

**Governance caution:** quorum and threshold changes alter how monetary votes are decided. Change them only after a recorded governance decision, and write the proposal reference in the change record if your process requires it.

[[shot:admin-settings|Administration Settings tab with Procurement budget, Index, Quorum, Issuance, Extraordinary, Retirement threshold, and XP rate fields|Organization settings change thresholds, budget, index rules, and the XP rate; saving requires a verified second factor.]]

[[shot:admin-settings-saved|Settings tab after saving with the Settings saved notice|Settings saved is recorded in the audit trail with your administrator account.]]

## Deadline suspensions (ADMIN with MFA)

Deadline suspensions are recorded on the **Governance** page, not under Admin.

1. Open **Governance** and scroll to **Deadline suspensions**.
2. Choose **Scope**: **Organization-wide**, **Bounty**, **Bounty milestone**, or **Individual member**.
3. Enter **Member id** for an individual extension or **Bounty or milestone id** for a project-specific extension.
4. Enter the **Original deadline** and **Revised deadline** (after the original and in the future).
5. Enter a **Reason** of at least 20 characters and press **Record suspension**.

**What happens next:** "Deadline suspension recorded." The table lists **Scope**, **Member**, **Original**, **Revised**, **Reason**, and **Authorized by**. **Common errors:** "MFA is required to record deadline suspensions."; "Enter a reason of at least 20 characters."; "Enter the member id for an individual extension."; "Enter the bounty or milestone id for a project-specific extension."

[[shot:admin-deadlines|Governance page Deadline suspensions panel with Scope, Member id, Bounty or milestone id, deadlines, Reason, and Record suspension|Deadline extensions are recorded with original and revised times and the authorizing administrator.]]

## Build Lab authoring (ADMIN)

Open **Build Lab → Author**. The tab lists scenarios and provides a form for **Code**, **Title**, **Mode**, **Difficulty**, **Reward XP**, and **Definition JSON** with **Save draft**, **Publish**, **Preview sandbox**, and **New scenario**. Press **Edit** on a scenario to load it (the code locks while editing). Saving creates a new version and unpublishes the scenario until you press **Publish**. Preview starts a sandbox session and never pays XP. **Common errors:** invalid JSON or schema errors are returned with the field message; a code must be a lowercase slug of 3-80 characters.

[[shot:admin-buildlab-author|Build Lab Author tab with scenario list and definition editor including Save draft, Publish, Preview sandbox, and New scenario|Authoring validates definitions, saves versions, previews sandbox sessions, and publishes.]]

## Atlas authoring and community objectives (ADMIN)

Open **Atlas** and scroll to **Atlas authoring**:

1. **Region draft:** enter **Region code**, **Name**, **Description**, **Sort order**, optional **Season code**, **Season starts**, **Season ends**, press **Save region draft**.
2. **Challenge draft:** enter **Challenge code**, **Title**, **Prompt**, **Kind** (Coding, Writing, Research, Design, Other), **Difficulty** (Intro, Standard, Advanced, Expert), **XP reward**, **Evidence required**, **Rubric JSON**, press **Save challenge draft**.
3. **Chapter draft:** enter **Chapter code**, **Region**, **Title**, **Description**, **Knowledge entry**, **Sort order**, **Prerequisite** (None or a chapter), **Scenario** (None or a Build Lab scenario), **Challenge** (None or a challenge), **XP reward**, press **Save chapter draft**.
4. **Publish:** choose **Content type** (Region, Challenge, Chapter), **Code**, and press **Publish**.

**Community objectives** (also on Atlas): administrators create a shared goal with **Code**, **Title**, **Description**, **Verified source** (Accepted bounty contributions, Accepted Atlas challenges, Completed Build Lab sessions), optional **Source filter**, **Threshold**, **Reward XP per participant**, **Starts**, and **Ends**, then press **Create objective**. Press **Settle** to check and pay a completed objective, or **Cancel** and confirm to stop it (final). **Common errors:** "Code must be a lowercase slug of 3 to 80 characters."; "Enter a title."; draft and publish actions return server validation messages.

[[shot:admin-atlas-author|Atlas page with Atlas authoring region, challenge, chapter, and publish forms and Community objectives|Atlas authoring saves drafts, publishes content, and manages community objectives.]]

## AI model pricing registry (ADMIN, DMC_MEMBER)

Open **AI subsidy** and scroll to **Model pricing registry**. Enter **Provider**, **Model**, **Version**, **Input price, USD per million tokens**, **Output price, USD per million tokens**, and **Official reference**, then press **Register model**. **What happens next:** "Model registered." and the model becomes available in claim forms. Use official price references only; do not invent prices.

[[shot:admin-ai-models|AI subsidy page Model pricing registry form with Provider, Model, Version, token prices, Official reference, and Register model|Only official model prices belong in the registry; claims compare against them.]]

## Related guide pages

- [Records, disclosures, and audit](records.html) to verify changes in the audit trail.
- [Money, treasury, printing, and assets](money.html) for budget and procurement effects.
- [Reviews, complaints, and sanctions](reviews.html) for member-facing decisions.
- [Roles and permissions](roles.html) for which roles see these tools.
