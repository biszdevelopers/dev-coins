---
title: Admin guide
description: Staff-only entry point for the DCMS administration guide, covering who may read each page, how the Admin screen is organized, and safe handling of member data.
section: Start here
order: 10
---

# DCMS Admin guide (staff only)

> **Staff roles only.** This guide is for people who hold a staff role in DCMS. Do not share its pages, and never paste real recovery codes, invitation codes, temporary passwords, or member personal data into tickets, chat, screenshots, or documentation. Member and public guides never link here; staff open this guide from the **Admin** page inside the signed-in app.

Every page in this guide lists the staff roles allowed to read it. The DCMS server enforces these roles using the guide manifest:

| Guide page | Allowed staff roles |
|---|---|
| This page (Admin guide) | ADMIN, EVALUATOR, AUDITOR, DMC_MEMBER, MARKET_ADMIN, BOUNTY_REVIEWER, ARCHIVE_ADMIN, TREASURY_ADMIN, APPEAL_REVIEWER, MODERATOR |
| [Members and accounts](members.html) | ADMIN |
| [Roles and permissions](roles.html) | ADMIN |
| [Reviews, complaints, and sanctions](reviews.html) | ADMIN, EVALUATOR, AUDITOR, BOUNTY_REVIEWER, MODERATOR, APPEAL_REVIEWER |
| [Money, treasury, printing, and assets](money.html) | ADMIN, AUDITOR, TREASURY_ADMIN |
| [Records, disclosures, and audit](records.html) | ADMIN, AUDITOR |
| [System settings and content tools](system.html) | ADMIN, AUDITOR |

The **Admin** section in the app appears for accounts with the **ADMIN**, **EVALUATOR**, or **AUDITOR** role. Other staff roles perform their work on the related screen: for example, treasury administrators use **Treasury**, bounty reviewers use **Bounties**, and evaluators resolve service disputes on **Services**. All staff roles are expected to follow least privilege: use only the tools your role needs.

[[shot:admin-overview|Administration page with Overview tab showing Deployment statistics and Recent activity|The Admin page opens on Overview with deployment statistics and recent audit activity for administrators and auditors.]]

[[video:admin-tour|Tour of the Admin page and staff tabs]]

## Where to start

1. Sign in with an account that has a staff role. Enable MFA under **Security** if you will change settings, approve sanctions, record deadline suspensions, or perform any action that asks for a verified second factor.
2. Open **Admin** from the **Staff** group in the navigation. On a narrow screen, open **Menu** first.
3. Use the tabs:
   - **Overview** — deployment statistics and recent audit activity (ADMIN, AUDITOR).
   - **Features** — feature flags and maintenance mode (ADMIN can toggle; AUDITOR reads).
   - **Members** — search members, add members, reset passwords, suspend, revoke sessions, anonymize, and edit assignable roles (ADMIN writes; AUDITOR reads).
   - **Settings** — organization thresholds, budget, index, and XP rate (ADMIN writes; AUDITOR reads).
   - **Audit** — the append-only audit trail (ADMIN, AUDITOR).
   - **Operations** — member directory, invitations, recovery codes, sanctions (when enabled), disclosures, complaints, and abuse review (ADMIN, EVALUATOR, AUDITOR; write actions are mostly ADMIN).
4. Open the matching Admin guide page above before performing a task for the first time.

## Safety rules for staff

- **One-time codes are shown once.** Invitation codes, recovery codes, and temporary passwords appear only at the moment they are created. Give them directly to the intended member through an agreed private channel and never store them in shared notes.
- **Confirm identity before issuing a recovery code or reset.** A recovery code or Reset password can take over an account. Verify who is asking.
- **Explain the next step to the member.** A member with a temporary password must choose a new password at next sign-in. A member with a recovery code uses **Forgot your password?** on the sign-in page.
- **Anonymize and deletion are permanent.** Read the confirmation dialogs before confirming.
- **Do not use real member data in examples or screenshots.** This guide uses synthetic values only.
- **Record reasons.** Feature flag changes, sanctions, disclosures, and many other actions ask for a reason or note that is written to the audit trail. Write a short, factual reason.

## Common staff questions

- **A member says they cannot sign in.** Start with [Members and accounts](members.html): check Status, then use a recovery code (member chooses a new password) or Reset password (temporary password the member must change). See the difference in [Members and accounts](members.html).
- **A member needs a role change.** See [Roles and permissions](roles.html). Only MARKET_ADMIN, BOUNTY_REVIEWER, AUDITOR, and MEMBER are assignable in the role editor; other roles are preserved read-only.
- **A complaint or abuse flag is waiting.** See [Reviews, complaints, and sanctions](reviews.html).
- **A feature disappeared from navigation.** Check **Admin → Features** and the feature flags section in [System settings and content tools](system.html).
- **You need to see who changed something.** Check **Admin → Audit** and the audit section in [Records, disclosures, and audit](records.html).
- **You need to change quorum, thresholds, budget, or XP rate.** See [System settings and content tools](system.html) and remember that monetary changes normally go through Governance proposals first.
