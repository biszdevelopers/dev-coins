---
title: Members and accounts
description: Staff guide for finding members, adding members, inviting new members, resetting passwords with a temporary password, issuing recovery codes, suspending or reactivating accounts, revoking sessions, and anonymizing accounts.
section: People
order: 20
---

# Members and accounts (ADMIN only)

This page covers the account tools on **Admin → Members** and the member-account tools on **Admin → Operations**: the member directory, adding a member, invitations, recovery codes, password resets, suspension, session revocation, and anonymization.

**Who can read this page:** ADMIN only. **Who can perform the actions:** ADMIN. Auditors have read-only access to the Members tab and the Operations complaint/abuse views; evaluators can read complaints and abuse flags but cannot change accounts. **Before you start:** enable MFA on **Security** if you have not already; some operations require a verified second factor.

[[shot:admin-members-overview|Administration Members tab with Search, Status, Role filters, Apply button, and the member table with Actions|The Members tab lists accounts with status, MFA, roles, and available actions. Your own account shows Current account instead of actions.]]

## Find a member

1. Open **Admin** and choose the **Members** tab.
2. Fill the filters: **Search** (username or display name), **Status** (**Any status**, **Active**, **Suspended**), and **Role** (**Any role** or a specific role code such as `ADMIN` or `MARKET_ADMIN`).
3. Press **Apply**.
4. Read "N member(s) matched." and the table: **Username**, **Name**, **Status**, **MFA**, **Roles**, **Actions**.

The **Operations** tab also shows a read-only **Members** table with **Username**, **Display name**, **Status**, **Roles**, and **MFA** for administrators.

**Common errors:** "Could not load members." — reload or sign in again. Remember you cannot suspend, reset, revoke, or anonymize your own account from this table; it shows "Current account" instead.

## Add a member directly

Use this when you already know the member and want to create their account now. For self-service, use an invitation instead.

1. Open **Admin → Operations**.
2. In the **Add a member** panel, enter **Username**, **Display name**, and a **Temporary password** of at least 12 characters.
3. In **Roles**, select one or more of **MARKET_ADMIN**, **BOUNTY_REVIEWER**, **AUDITOR**, **MEMBER**.
4. Press **Create member**.

**What happens next:** the notice says "Member created." The member appears in the directory and can sign in with the username and temporary password. DCMS requires them to choose a new password before using the workspace. Give them the username and temporary password privately.

[[shot:admin-members-add|Operations tab Add a member panel with Username, Display name, Temporary password, Roles, and Create member|Add a member with a temporary password and at least one role; the member must change the password at first sign-in.]]

**Common errors:** "Enter a username."; "Enter a display name."; "Enter a temporary password."; "The password must be at least 12 characters."; "Select at least one role."; the server rejects duplicate usernames or invalid roles.

## Create an invitation

Invitations let a verified person create their own account. Each code works once and grants the opening allocation.

1. Open **Admin → Operations** and find **Member invitations**.
2. In **Roles**, pick optional roles (defaults to **MEMBER** when none is selected).
3. In **Valid for hours**, enter a duration from 1 to 720 (default 168, one week).
4. Press **Create invitation**.
5. The new code appears in the read-only field under "Give this code to the new member. It is shown once." Click the field to select the code, then copy it and send it privately.

**What happens next:** the notice says "Invitation created." The list below (**Code ID**, **Roles**, **Status**, **Created**, **Expires**, **Action**) shows the invitation. The member redeems it on the sign-in page under **Have an invitation code?**. While the invitation is **ACTIVE**, press **Revoke** to cancel it.

[[shot:admin-members-invite|Member invitations panel with Roles, Valid for hours, Create invitation, issued code field, and invitations table|The invitation code is shown once after creation; copy it to a private channel before leaving the page.]]

[[video:admin-invite-member|Create and revoke a member invitation]]

**Common errors:** "Enter a duration between 1 and 720 hours."; "Could not load invitations."; "Invitation revoked." after a successful revoke. If a member reports an invalid code, check that it is still **ACTIVE** and not expired, or create a new one.

## Issue a recovery code (member chooses a new password)

A recovery code is for a member who cannot sign in. It lets them choose their own new password, ends existing sessions, and (when **Clear MFA** is ticked) removes the old authenticator. This is different from **Reset password** on the Members tab, which sets a temporary password immediately.

1. Open **Admin → Operations** and find **Issue a recovery code**.
2. Enter the member's **Username**.
3. Enter **Valid for minutes** from 5 to 1440 (default 60).
4. Leave **Clear MFA** ticked if the member lost their authenticator; clear it if MFA should stay.
5. Press **Issue recovery code**.
6. Copy the code shown once under "Give this code to the member. It is shown once." and give it to the member privately.

**What happens next:** the notice says "Recovery code issued." The member opens **Forgot your password?** on the sign-in page, enters the code, and chooses a new password. Existing sessions end.

[[shot:admin-members-recovery|Issue a recovery code panel with Username, Valid for minutes, Clear MFA, Issue recovery code, and issued code field|Confirm the member's identity before issuing a recovery code; the code is shown once.]]

[[video:admin-recovery-code|Issue a recovery code for a locked-out member]]

**Common errors:** "Enter a username."; "Enter a duration between 5 and 1440 minutes."; "No member with that username was found." The username must match an account loaded in the member directory.

## Reset a password with a temporary password

Use **Reset password** when you will give the member a new temporary password directly. Reset password sets a one-time temporary password, ends existing sessions, and clears MFA.

1. Open **Admin → Members**.
2. Find the member and press **Reset password** in their row.
3. Read the confirmation dialog titled "Reset password for <username>". It warns: "A temporary password will be shown once.", "Existing sessions end.", and "MFA will be cleared so the member can set up a new authenticator."
4. Press **Reset password and MFA** to continue, or cancel.
5. In the **Temporary password for <username>** panel, press **Copy temporary password** (the status says "Copied to clipboard." or "Password selected. Press Ctrl+C to copy.") and send it privately.
6. Press **Close** when you are done.

**What happens next:** the member signs in with the temporary password and must choose a new password on the **Choose a new password** screen. Their old sessions are signed out and MFA is cleared, so they must enroll an authenticator again if they use MFA.

[[shot:admin-members-reset|Temporary password panel for a member with read-only Temporary password field, Copy temporary password, and Close|The temporary password is shown once; copy it and send it privately, then press Close.]]

[[video:admin-reset-password|Reset a member password and copy the temporary password]]

**Common errors:** "Reset password" is not offered for the system account or your own account. If the server reports "The password was reset, but no temporary password was returned. Reset again to get a new one.", repeat the reset to obtain a new temporary password. If the member loses the temporary password before using it, run Reset password again.

## Suspend or reactivate a member

1. Open **Admin → Members** and find the member.
2. Press **Suspend** for an **Active** account, or **Reactivate** for a **Suspended** account.
3. The table reloads with the new status.

**What happens next:** the notice says "Member updated." Suspended members cannot use their account until reactivated. Suspension here is an account access control; formal sanctions with evidence and appeal rights are recorded separately under **Operations → Sanctions** (see [Reviews, complaints, and sanctions](reviews.html)).

[[shot:admin-members-suspend|Members table with a Suspend action on an active member and Member updated notice|Suspend pauses access; Reactivate restores it. Both are audited.]]

[[video:admin-suspend-member|Suspend and reactivate a member account]]

**Common errors:** you cannot suspend yourself; the server refuses actions on the system account. If the button does nothing, reload the member list.

## Revoke all sessions for a member

Use this when a member's session may be compromised or they need to be signed out everywhere without changing their password.

1. In **Admin → Members**, press **Revoke sessions** in the member's row.
2. Review the dialog "Revoke sessions for <username>?" — "Every active session for this member will be signed out." and "They can sign in again with their current password."
3. Press **Revoke sessions**.

**What happens next:** the notice says "Member sessions revoked." The member must sign in again with their current password. MFA and password are unchanged.

[[shot:admin-members-sessions|Revoke sessions confirmation dialog for a member|Revoking sessions signs the member out everywhere without changing their password.]]

## Anonymize a member account

Anonymization permanently removes personal details from the account and cannot be undone. It is separate from account deletion requests, which arrive as complaints for review.

1. In **Admin → Members**, press **Anonymize** in the member's row.
2. In the dialog "Anonymize <username>?", read the warning and type `ANONYMIZE` into **Type ANONYMIZE to confirm**.
3. Press **Anonymize member**.
4. If you type anything other than `ANONYMIZE`, nothing happens.

**What happens next:** the notice says "Member anonymized." and the member list reloads. Financial and audit records remain for accounting and legal retention; the personal details are removed. **Common errors:** the confirmation text is case sensitive and must be exactly `ANONYMIZE`; the action is not available for your own account or the system account.

[[shot:admin-members-anonymize|Anonymize confirmation dialog with the Type ANONYMIZE to confirm field|Anonymization is permanent; type ANONYMIZE to confirm after reading the warning.]]

## Related guide pages

- [Roles and permissions](roles.html) for assignable and read-only roles.
- [Reviews, complaints, and sanctions](reviews.html) for sanctions, complaints, and abuse flags.
- [Records, disclosures, and audit](records.html) to review the audit trail after account changes.
- Public member guidance for the affected member lives on the sign-in page; give them the relevant instructions verbally or point them to the sign-in screen help.
