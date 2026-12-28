---
title: Sign in, invitations, and account recovery
description: How to sign in, redeem an invitation code, recover a locked account with a code or temporary password, and complete a forced password change.
section: Get started
order: 30
---

# Sign in, invitations, and account recovery

The sign-in page is the front door of DCMS. It handles normal sign-in, invitations for new members, recovery when you cannot sign in, and accounts that must choose a new password first.

**Who this is for:** everyone. **Before you start:** have your username and password ready. For an invitation you need the one-time invitation code from an administrator. For a locked account you need a recovery code or temporary password from an administrator.

[[shot:sign-in-overview|DCMS sign-in page with Username, Password, Sign in, and the organization, invitation, and recovery expandable sections|The sign-in page. Invitation and recovery forms live in the expandable sections below the main form.]]

## Sign in

1. Open the DCMS sign-in page.
2. Enter your **Username**.
3. Enter your **Password**. Use the show-password button inside the field if you want to check what you typed.
4. Press **Sign in**.
5. If your account uses multi-factor authentication (MFA), an **Authenticator code** field appears. Enter the current 6-digit code from your authenticator app and press **Sign in** again.

**What happens next:** you land on the **Dashboard**. If an administrator gave you a temporary password, DCMS opens the **Choose a new password** screen first (see below).

[[shot:sign-in-mfa|Sign-in form after the server asks for an authenticator code|MFA step: enter the code from your authenticator app and press Sign in again.]]

**Common sign-in errors:**

| Message | What to do |
|---|---|
| "Enter your username." / "Enter your password." | Fill in both fields. |
| "Invalid username or password." | Check spelling and capitals (usernames are not case sensitive). If it still fails, ask an administrator for a recovery code. |
| "Invalid username, password, or authenticator code." | Re-enter the current authenticator code; codes change every 30 seconds. Make sure your device clock is accurate. |
| "Enter the organization or classroom slug, then sign in again." | Open **Signing in to a classroom or another organization?** and enter the slug your administrator gave you. Leave it blank for the default developers club. |
| "Your session expired or you need to sign in. Sign in again to continue." | Your previous session ended. Sign in again; your work is saved. |

## Redeem an invitation code

New members join with a one-time invitation code. The code works once and grants the opening allocation set by your organization.

1. On the sign-in page, open **Have an invitation code?**.
2. Enter the 64-character **Invitation code** exactly as given, without spaces.
3. Choose a **Username**. Use 3 to 40 characters: lowercase letters a-z, numbers 0-9, underscore, dot, or dash.
4. Enter a **Display name** (your name as other members see it).
5. Choose a **Password** of at least 12 characters, then repeat it in **Confirm password**.
6. Press **Create account**.

**What happens next:** a notice says your account is ready and your username is filled in on the sign-in form. Sign in with the username and password you chose.

[[shot:sign-in-invitation-form|Open invitation form with Invitation code, Username, Display name, Password, and Confirm password|Redeem an invitation: paste the one-time code, pick a username, and choose a password of at least 12 characters.]]

[[video:redeem-invitation|Redeem an invitation code and create an account]]

**Common errors:**

- "Enter the 64-character invitation code." The code is incomplete or has an extra character. Copy it again; spaces at the start or end are ignored.
- "Use 3-40 characters: a-z, 0-9, underscore, dot, or dash." Change the username.
- "The password must be at least 12 characters." Choose a longer password.
- "The passwords do not match." Type the same password in both fields.
- The server rejects the code: it may be expired, already used, or revoked. Ask an administrator for a new invitation.

[[shot:sign-in-invitation-result|Sign-in form after a successful invitation with the ready notice and username filled in|After redeeming an invitation the username is filled in; sign in with the password you just chose.]]

## Complete a forced password change (temporary password)

If an administrator reset your password, DCMS shows **Choose a new password** as soon as you sign in. The temporary password stops working after this step.

1. In **Temporary password**, enter the temporary password the administrator gave you.
2. Choose a **New password** of at least 12 characters.
3. Repeat it in **Confirm new password**.
4. If MFA is enabled on the account, enter the current **Authenticator code**.
5. Press **Save new password**.

**What happens next:** the notice says "Password changed. Loading your workspace..." and the screen you asked for opens. Ask the administrator for a new temporary password if you lose it before finishing; do not reuse the temporary one.

[[shot:sign-in-first-password-change|Forced Choose a new password screen with Temporary password, New password, Confirm new password, and Save new password|The forced password change screen after an administrator reset your password.]]

**Common errors:** "Enter your temporary password."; "The new password must be at least 12 characters."; "The new passwords do not match."; "Enter your authenticator code." Correct the field and press **Save new password** again.

## Recover an account with a recovery code

Use this when you forgot your password or lost access to your authenticator app. An administrator issues the one-time code after confirming who you are. A recovery code resets your password, ends every existing session, and (if the administrator chose) clears MFA.

1. On the sign-in page, open **Forgot your password?**.
2. Enter the 64-character **Recovery code**.
3. Choose a **New password** (at least 12 characters) and repeat it in **Confirm new password**.
4. Press **Reset password**.

**What happens next:** a notice says your password was reset and your username is filled in. Sign in with the new password. If MFA was cleared, you will be asked to set up a new authenticator under **Security** after signing in.

[[shot:sign-in-recover-form|Open recovery form with Recovery code, New password, Confirm new password, and Reset password|Recover an account with the one-time recovery code from an administrator.]]

[[shot:sign-in-recover-result|Sign-in form after a successful password reset with the reset notice and username filled in|After a reset, sign in with the new password.]]

[[video:sign-in|Sign in to DCMS, including the MFA step]]

[[video:recover-account|Recover a locked account with a recovery code]]

**Common errors:** "Enter the 64-character recovery code." means the code is incomplete or already used. "The password must be at least 12 characters." and "The passwords do not match." are checked before sending. If the server says the code is invalid or expired, ask an administrator to issue a new one.

## If you are still stuck

- A recovery code or temporary password only comes from an administrator. Staff never ask you to share your password or authenticator code with them.
- If you can sign in but MFA is lost, ask an administrator for a recovery code with **Clear MFA** ticked.
- For other problems see [Troubleshooting](troubleshooting.html) or the [Glossary](glossary.html) for **Recovery code**, **MFA**, and **Session**.
