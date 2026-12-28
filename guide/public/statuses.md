---
title: Statuses
description: What each status label means across wallets, bounties, evidence, orders, proposals, and admin screens.
section: Reference
order: 230
---

# Statuses

DCMS uses uppercase status codes in its data and friendly labels in the interface. The table lists the common labels and what they mean, followed by screen-specific status sets.

## General labels

| Label | Meaning |
|---|---|
| Open | Available for action |
| Closed | No longer accepts action |
| Active | Currently in effect |
| Suspended | Access is paused until reinstated |
| Pending | Waiting for a decision or action |
| Submitted | Sent and waiting for review |
| Approved | Accepted and ready for the next step |
| Rejected | Not accepted; read the note for details |
| Dismissed | Closed without further action |
| Upheld | The original decision was confirmed |
| Overturned | The original decision was replaced |
| Cancelled | Stopped before completion |
| Completed | Finished successfully |
| Expired | The deadline has passed |
| Draft | Saved but not yet published |
| Published | Visible to other members |
| Issued | The code or record has been created |
| Used | This one-time item has already been used |
| Revoked | Withdrawn before use |
| Executed | The decision has been carried out |
| Queued | Waiting in line for processing |
| Reviewed | A reviewer has checked this item |
| Disputed | A problem was reported and needs resolution |
| Resolved | The issue has been settled |
| Refunded | The payment was returned |
| Delivered | The item or service was handed over |
| Paid | The payment has been made |
| Quarantined | Held for review before it can be used |
| Clean | Passed the safety scan |
| In progress | Work has started but is not finished |
| Failed | The attempt did not complete |
| Waiting for review | A reviewer needs to check this |
| Changes requested | The reviewer asked for edits |
| Defence requested | The participant needs to answer questions |
| Provisional | Temporary until confirmed |
| Final | Confirmed and no longer provisional |
| Archived | Kept for records but no longer active |

## Bounties

Bounties also use these codes in filters and tables: **DRAFT** (not yet published), **OPEN** (claimable), **CLAIMED** (assigned, work in progress), **SUBMITTED** (work waiting for a reviewer), **UNDER_REVIEW** (review started), **ACCEPTED** (final approval and payout), **REVISION_REQUESTED** (resubmit after changes), **REJECTED**, and **CANCELLED**. The page status list shows the readable form, for example "Under review" or "Revision requested". Submissions move through **Submitted**, **Accepted**, **Revision requested**, or **Rejected**. Teams show member status **Pending** (waiting for leader approval) or **Active**.

## Evidence

Evidence statuses: **Quarantined** (new, waiting for review), **Verified**, **Insufficient**, **Irrelevant**, **Disputed**, **Rejected**, and **Clarification required**. The scan column shows **Clean** or **Pending** (or a failed scan message). Only **Verified** evidence can be chosen as a profile picture.

## Shop, print, and service orders

- **Treasury shop orders:** **Reserved** (DC held, awaiting your confirmation), **Completed**, **Cancelled**, **Disputed**, **Refunded**.
- **Print orders:** **Submitted**, **Approved**, **In batch/Queued**, **Ready**, **Delivered**, **Cancelled**, and dispute/defect states; the Actions column cancels only **Submitted** orders and reports defects on **Delivered** orders.
- **Service orders:** **Held** (escrow), **Delivered** (provider delivered, buyer confirms), **Completed**, **Disputed**, **Refunded**, **Cancelled**.

## Markets and auctions

- **Market orders:** **Open** (resting on the book), **Partial** (partly filled, remainder resting), **Filled**, **Cancelled**.
- **Auctions:** **Open** (bidding), **Pending receipt** (winner must confirm or dispute), **Settled**, **Failed**, **Cancelled/Resolved**. Bids are **Winning**, **Outbid**, or **Rejected** as shown in the Bids table.

## Governance and AI subsidy

- **Proposals:** **Open**, **Approved**, **Rejected**, **Executed**, **Cancelled**.
- **AI subsidy claims:** **Submitted**, **Under review**, **Settled**, **Rejected**. **Appeals:** **Open**, **Upheld**, **Overturned**, **Dismissed**.

## Archive

- **Cards and catalog:** **Owned** / **Missing** filters; card treatments (Standard, Foil, and others); listings are **Active**, **Sold**, or **Cancelled**; offers and swaps are **Pending**, **Accepted**, **Rejected**, **Countered**, or **Cancelled**.
- **Scratch cards:** unrevealed or **Revealed** for the current qualifying week.

## Admin and account labels

- **Members:** **Active**, **Suspended**, **System** (built-in system account). Invitations: **Active**, **Used**, **Revoked**, **Expired**.
- **Sanctions:** **Proposed** (waiting for administrator approval), **Active**, **Rejected**, **Appealed**, **Upheld**, **Overturned**, **Expired**.
- **Abuse flags:** **Open**, **Reviewed**, **Dismissed**.
- **Assets:** **In inventory**, **Auctioned**, **Disposed**, and lifecycle statuses; disposal proposals are **Proposed**, **Approved**, or **Rejected**.
- **Deadline suspensions:** recorded and listed with their scope and authorizing administrator.

If a label is not listed here, the description next to it on the screen and the server message explain what happened.
