---
title: Troubleshooting
description: Fix common DCMS problems such as sign-in failures, missing sections, disabled features, stuck orders, upload errors, display issues, and session expiry.
section: Reference
order: 240
---

# Troubleshooting

Use this page when something does not work as expected. Start with the message shown in the app; most errors are specific and tell you which field to fix.

## Sign-in and account access

| Problem | What to do |
|---|---|
| "Invalid username or password." | Check spelling and use the show-password button. Usernames are not case sensitive; passwords are. If it still fails, ask an administrator for a recovery code (valid for a limited time) or a temporary password. |
| "Your session expired or you need to sign in." | Sign in again. Unsaved form text is lost; saved records are not. |
| "Enter the organization or classroom slug..." | Open **Signing in to a classroom or another organization?** and enter the slug your administrator gave you. Leave it blank for the default organization. |
| Stuck at **Choose a new password** | Enter the temporary password the administrator gave you, a new password of at least 12 characters, and your authenticator code if MFA is enabled. Ask for a new temporary password if the old one expired or was lost. |
| Lost your authenticator app | Ask an administrator to issue a recovery code with **Clear MFA** ticked, then set up MFA again under **Security**. |
| "MFA is required to vote" or "MFA is required to record deadline suspensions" | Enable MFA on [Security](security.html), then return to the task. |

## A section or button is missing

- **Feature disabled:** administrators can turn features on or off. If a section in this guide is not in your navigation, the feature is probably off for your organization. Ask an administrator.
- **Role needed:** staff tools, voting, creating bounties, and some panels only appear for specific roles. For example, **Cast your vote** and **Create a proposal** need the DMC member role; **Add an asset** needs a DMC member or administrator; **Manage shop** needs an administrator or market administrator.
- **Simple mode:** turns off nothing, but reduces visible navigation to the main groups. Open **All sections** in the navigation to see the rest, or turn Simple mode off in the header.
- **Wrong status:** buttons such as **Claim bounty**, **Submit work**, **Confirm delivery**, **Pay** or **Confirm**, **Cancel order**, and **Report defect** appear only while the record is in the right status and you are the right person.

## "Could not load ..." messages

A panel that says "Could not load ..." usually means the session expired or the server returned an error. Try:

1. Press **Refresh** on the panel or reload the browser page.
2. Sign out and sign in again.
3. If other pages work, the feature may be disabled or your role may not have access.
4. If the error repeats, note the exact message and time, and file a complaint or tell an administrator.

## Evidence uploads

- **"The file exceeds the 20 MB limit."** Compress or split the file before uploading.
- **"The file is empty."** Choose a file with content.
- **"Enter the associated record id."** Choose the association and paste the record id, or choose **General** if the file is not tied to a record.
- **Upload stops part-way:** keep the page open until progress reaches 100%. Very large files over a slow connection may fail at a chunk; try again on a stable connection.
- **File stays Quarantined:** it needs review by an administrator or auditor. A profile picture also needs **Verified** status and **Organization** visibility.

## Money, orders, and balances

- **Insufficient DC or units:** check **Wallet** and open orders. Cancel open orders in **Markets** to release reserved funds.
- **Order placed but not filled:** limit orders wait for a matching order. Check **Your orders** and the order book; cancel and re-place if you want a different price.
- **Wrong amount or recipient in a transfer:** transfers are final. File a complaint with the transaction ID; an administrator will review it.
- **DC-to-XP conversion failed with "Get a new quote before confirming."** The rate changed. Enter the amount and press **Get quote** again.
- **Shop or print order stuck:** Reserved shop orders need **Confirm delivery**; submitted print orders can be **Cancel**led for a refund until production starts.
- **Escrow service order:** the provider must **Deliver** and then the buyer must **Confirm** before payment releases. If work is wrong, open a **Dispute** before confirming.

## Bounties, Atlas, and Build Lab

- **Cannot claim a bounty:** it may no longer be **OPEN**, you may have created it, or you may be its reviewer. Registration deadlines are enforced.
- **Cannot submit work:** the bounty must be **CLAIMED** or **REVISION_REQUESTED**, and you must be the claimant or a joined team member.
- **Chapter will not complete:** check the chapter's **Requirement** column; a prerequisite chapter, Build Lab scenario, or accepted challenge may be missing.
- **Build Lab card will not play:** patch and regression cards need a defect target; investigation cards need a component. Check whose turn it is.

## Display and accessibility

- **Text is too small:** turn on **Simple mode** in the header or zoom the browser.
- **Colors are hard to read or you prefer dark:** press **Dark mode** (or **Light mode**) in the header. The choice is remembered in this browser and shared with this guide.
- **Menus cover the screen on a phone:** press **Menu** to close the navigation; use the guide's **Contents** button to open or hide its sidebar. Tables scroll horizontally when needed.
- **Keyboard focus is hard to see:** press Tab; a dotted outline marks the focused control.

## Complaints, appeals, and corrections

- **Complaint about a trade, conduct, or decision:** use **File a complaint** on the [Dashboard](dashboard.html) and keep the reference number.
- **Sanction appeal:** use the **Sanctions** panel on [Security](security.html) within seven days.
- **AI subsidy disagreement:** use **AI subsidy appeals** on [AI subsidy](ai-subsidy.html).
- **Account deletion:** use **Account deletion request** on [Security](security.html). Financial and audit records may be retained.

## Related pages

- [Sign in, invitations, and account recovery](sign-in.html)
- [Statuses](statuses.html)
- [Glossary](glossary.html)
- [Dashboard](dashboard.html)
