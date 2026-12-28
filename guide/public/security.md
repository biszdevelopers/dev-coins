---
title: Security and privacy
description: Enable or disable multi-factor authentication, change your password, export your personal data, request account deletion, and appeal a sanction.
section: Your account
order: 210
---

# Security and privacy

The **Security** page (listed as **Security** in the navigation) holds account protection, password changes, your personal data export, account deletion requests, and sanctions on your account.

**Who this is for:** every signed-in member. **Before you start:** sign in. To change MFA settings you need your current password and an authenticator app (for example a phone app that generates 6-digit codes).

[[shot:security-overview|Security and privacy page with Account security, Change password, Export your data, Account deletion request, and Sanctions|Security and privacy: MFA, password, data export, deletion request, and sanctions.]]

## Enable multi-factor authentication (MFA)

MFA adds a 6-digit code from an authenticator app to sign-in and to sensitive actions. DevCoin Monetary Council (DMC) monetary actions, including creating proposals and voting, require MFA.

1. Open **Security**.
2. Under **Account security**, enter your **Current password**.
3. Press **Start MFA enrollment**.
4. A **Complete MFA enrollment** panel appears with a **Secret** and an **Authenticator URI**. Add the secret to your authenticator app, or use **Open authenticator link** on a device that supports `otpauth://` links.
5. Enter the current 6-digit code from the app in **Authenticator code**.
6. Press **Confirm MFA**.

**What happens next:** the notice says "MFA enabled." The line "Multi-factor authentication: Enabled" appears and future sign-ins ask for a code after your password.

[[shot:security-mfa-enroll|Complete MFA enrollment panel with Secret, Authenticator URI, Authenticator code, and Confirm MFA|Add the secret to your authenticator app, then confirm with the current code.]]

[[video:security-enable-mfa|Enable multi-factor authentication]]

**Common errors:** "Enter your current password."; "Enter the authenticator code."; "The server did not return an MFA enrollment." — reload and try again. An invalid code message means the code did not match; wait for the next code and retry. If you lose the authenticator later, ask an administrator for a recovery code with **Clear MFA** ticked.

## Disable MFA

1. Under **Account security**, when MFA is enabled, enter your **Current password**.
2. Enter the current **Authenticator code**.
3. Press **Disable MFA**.

**What happens next:** the notice says "MFA disabled." If you are a DMC member you cannot create proposals or vote until you enable MFA again.

## Change your password

1. In **Change password**, enter your **Current password**.
2. Enter a **New password** of at least 12 characters and repeat it in **Confirm new password**.
3. If MFA is enabled, enter the current **Authenticator code**.
4. Press **Change password**.

**What happens next:** the notice says "Password changed." and the form clears. Other sessions are not signed out by a password change; use an administrator if you need sessions revoked.

[[shot:security-password-result|Change password panel after a successful change with the Password changed notice|A successful password change clears the form and shows the confirmation.]]

[[video:security-change-password|Change your password]]

**Common errors:** "Enter your current password."; "New password must be at least 12 characters."; "New passwords do not match."; "Enter your authenticator code." Fix the field and submit again.

## Export your data

1. In **Export your data**, press **Preview export** to see the JSON in the page.
2. Press **Download my data (JSON)** to save `dcms-export.json` to your computer.

The export contains your member records and ledger activity. Keep it private because it includes personal and account details. **Common error:** "The export was empty." if the server returned no data; try again or contact an administrator.

## Request account deletion

1. In **Account deletion request**, enter a **Reason**.
2. Press **Request account deletion**.

**What happens next:** the request is recorded as a complaint for review and you see a reference number and status. Financial and audit records may be retained where legally required. An administrator reviews the request; deletion is not instant and cannot be undone once completed.

**Common error:** "Enter a reason."; "Reason must be 2000 characters or fewer."

## Appeal a sanction

If the sanctions feature is enabled, the **Sanctions** panel lists sanctions on your account (**Kind**, **Status**, **Reason**, **Starts**, **Ends**) and lets you appeal an active one within seven days.

1. In the **Appeal** form, choose the **Sanction** from the list of active sanctions.
2. Enter a **Reason** explaining why the sanction should be reviewed.
3. Optionally add **Evidence** (text).
4. Press **Appeal**.

**What happens next:** the notice says "Appeal recorded." The sanction status becomes appealed and an administrator or appeal reviewer records a decision (Upheld or Overturned).

**Common errors:** "No active sanction can be appealed." — there is no active sanction available to appeal, or the seven-day window has passed.

## Related tasks

- [Sign in, invitations, and account recovery](sign-in.html) for recovery codes and temporary passwords.
- [Governance](governance.html) for the MFA requirement on DMC actions.
- [Glossary](glossary.html) for **MFA**, **Sanction**, and **Appeal**.
- [Troubleshooting](troubleshooting.html) for session and data-export problems.
