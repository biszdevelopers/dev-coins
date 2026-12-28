---
title: Roles and permissions
description: Staff guide to DCMS staff and member roles, which roles are assignable in the role editor, how to edit a member's roles, and how to grant least privilege.
section: People
order: 30
---

# Roles and permissions (ADMIN only)

DCMS uses role codes to decide which screens and actions an account can use. This page explains each role, how role editing works on **Admin → Members**, and why some roles appear read-only.

**Who can read this page:** ADMIN only. **Who can assign roles:** ADMIN, through the role editor for the assignable roles and through member creation or invitations for the same assignable set. **Before you start:** decide which permissions the member actually needs; grant the smallest set.

[[shot:admin-roles-editor|Roles for username panel with read-only role checkboxes, assignable role checkboxes, Save roles button|Roles outside the assignable set are shown checked and disabled; only MARKET_ADMIN, BOUNTY_REVIEWER, AUDITOR, and MEMBER can be changed here.]]

## Role codes

| Role | What it is for | Assignable in the role editor? |
|---|---|---|
| **ADMIN** | Manages members, roles, sanctions, recovery, settings, and administrative records | No (read-only) |
| **MEMBER** | Uses the wallet, bounties, markets, learning features, and member services | Yes |
| **DMC_MEMBER** | Votes on monetary proposals and approves issuance or retirement within the constitution | No (read-only) |
| **EVALUATOR** | Reviews bounty submissions, evidence, and evaluations assigned to them | No (read-only) |
| **MARKET_ADMIN** | Manages market reference data and exchange records; helps with treasury, printing, and asset lifecycle | Yes |
| **BOUNTY_REVIEWER** | Reviews and judges bounty work and defences; can create bounties and review content proposals | Yes |
| **AUDITOR** | Reads operational records, reviews evidence, and checks audit and integrity information | Yes |
| **ARCHIVE_ADMIN** | Maintains Archive card definitions and related content | No (read-only) |
| **TREASURY_ADMIN** | Manages shop inventory, orders, procurement, and treasury records | No (read-only) |
| **APPEAL_REVIEWER** | Reviews appeals and records decisions | No (read-only) |
| **MODERATOR** | Reviews abuse flags and member conduct records | No (read-only) |

**Who can open the Admin page in the app:** accounts with **ADMIN**, **EVALUATOR**, or **AUDITOR**. Other staff roles use their related screens (Treasury, Printing, Bounties, Evidence, Analytics) and the Admin guide pages their manifest roles allow. The Admin guide page access list is in the [Admin guide home](index.html).

## Edit a member's roles

1. Open **Admin** and choose the **Members** tab.
2. Find the member and press **Roles** in their row.
3. The **Roles for <username>** panel appears below the member table.
4. Roles the member already holds outside the assignable set (for example ADMIN or DMC_MEMBER) are shown ticked and disabled with the note "Roles outside the assignable set are read-only here." They are preserved automatically when you save.
5. Tick or untick the assignable roles: **MARKET_ADMIN**, **BOUNTY_REVIEWER**, **AUDITOR**, **MEMBER**.
6. Press **Save roles**.

**What happens next:** the notice says "Roles updated." The member table reloads with the new role list and the editor closes. The change is written to the audit trail.

[[shot:admin-roles-saved|Members tab after saving roles with the Roles updated notice and the updated roles column|Saving roles reloads the table; the role change appears in the member's Roles column and in the audit trail.]]

[[video:admin-roles|Edit a member's assignable roles]]

**Common errors:**
- The **Roles** button is missing for your own account ("Current account") and for the built-in system account. Ask another administrator to change your roles.
- "Could not load members." — reload and try again.
- The server rejects the save when a role is not assignable or the member is a system account; read the message in the notice bar.

## Granting roles outside the assignable set

Roles such as ADMIN, DMC_MEMBER, EVALUATOR, ARCHIVE_ADMIN, TREASURY_ADMIN, APPEAL_REVIEWER, and MODERATOR are deliberately not editable in the Admin role editor. They are granted outside this screen by the operator's bootstrap or database administration process, which should be recorded in change management. Do not try to work around this in the browser.

## Least-privilege examples

- A member who only participates in the economy needs **MEMBER**.
- A member who helps review bounties needs **BOUNTY_REVIEWER**; add **MEMBER** if they also use member features.
- A member who only audits records needs **AUDITOR** (which also lets them open the Admin page and read control-plane tabs without changing them).
- A member who handles exchange and treasury operations needs **MARKET_ADMIN**; treasury-specific administration may also need operator-granted roles.
- Remove roles when duties end. Review role membership whenever a member leaves a staff duty; the audit trail records every change.

## Related guide pages

- [Members and accounts](members.html) for adding members and invitations with roles.
- [Reviews, complaints, and sanctions](reviews.html) for what evaluators, moderators, appeal reviewers, and bounty reviewers do.
- [Money, treasury, printing, and assets](money.html) for treasury and market administrator duties.
- [Records, disclosures, and audit](records.html) for auditor duties.
- [System settings and content tools](system.html) for administrator control-plane settings.
