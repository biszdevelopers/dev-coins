---
title: Printing
description: Order physical print editions of Archive cards, track print orders, cancel or report defects, and (for administrators) manage editions, production batches, shipments, and batch exports.
section: Money
order: 80
---

# Printing

Printing turns eligible Archive cards into physical print editions. A member pays DC for an edition, an administrator approves the order, assigns it to a production batch, marks it ready and delivered, and records shipment details. Digital ownership of the card stays in your Archive binder.

**Who this is for:** every signed-in member can order editions and view **My print orders**. Administrators and market administrators also see **Manage**. **Before you start:** sign in and have enough DC for the order, plus a delivery address.

[[shot:printing-overview|Printing page with Editions tab, Available print editions table, and Edition, Quantity, Delivery address, Submit print order form|The Editions tab lists active editions with card, DC price, quantity limit, and status.]]

## Order a print edition

1. Open **Printing** from **Money**.
2. On the **Editions** tab, read **Available print editions**: **Edition**, **Card**, **Price**, **Limit**, **Status**.
3. In the order form choose the **Edition**, enter a **Quantity** of 1 or more, and type your **Delivery address**. The address is handled as private evidence.
4. Press **Submit print order**.

**What happens next:** the notice says "Print order submitted and paid in DC." The order appears under **My print orders** as **Submitted**. **Common errors:** "No print edition is available."; "Enter a delivery address." / "Delivery address must be 1000 characters or fewer."; "Enter a positive quantity." If there are no active editions the list says "No print editions are active."

[[video:printing-order|Order a physical print edition]]

## Track, cancel, or report a defect

1. Open the **My print orders** tab.
2. The table lists **Edition**, **Card**, **Quantity**, **Total**, **Status**, **Batch**, and **Actions**.
3. While an order is **Submitted**, press **Cancel** and confirm (**Cancel and refund**) to cancel and get your DC back.
4. After an order is **Delivered** (and it is yours), press **Report defect**, describe **What is wrong with the card**, and submit the report. An administrator can authorize a reprint or refund.

**What happens next:** "Print order cancelled and refunded." or "Reprint requested." Order statuses move through **Submitted**, **Approved**, **In batch**, **Ready**, **Delivered**, **Cancelled**, or **Disputed** depending on the server workflow.

[[shot:printing-order-result|My print orders tab showing order status, batch code, and Cancel or Report defect actions|Submitted orders can be cancelled; delivered orders can report a defect.]]

[[shot:printing-defect-report|Report defect dialog asking what is wrong with the card|Describe the defect; the report goes to printing staff for a reprint or refund decision.]]

**Common errors:** "Describe the defect." requires at least 3 characters. **Cancel** is only offered while the order is **Submitted**; later stages are handled by staff.

## Administrator: manage editions and orders

Administrators and market administrators see the **Manage** tab with five forms.

### Create a draft edition

1. Choose the **Card** (only print-eligible cards are listed), enter **Edition code**, **Edition name**, **Price in DC**, and **Quantity limit** (default 20).
2. Press **Create draft edition**.

**What happens next:** "Draft print edition created." The edition appears in the table with status **Draft**. **Common errors:** "Enter a card, code, name, price, and limit."; the price must be positive DC.

### Change an edition's status

1. Choose the **Edition**, choose **Status** (**Activate production**, **Pause**, or **Retire**), and enter **Authorization reference** (required for activation).
2. Press **Apply edition status**.

**What happens next:** "Edition status updated." Only **Active** editions can be ordered by members.

### Move an order through production

1. In **Apply order action**, choose the **Order**, choose an **Action**, fill **Batch code** when starting a batch (**Start batch**) and an optional **Resolution note** when needed.
2. Press **Apply order action**.

Actions: **Approve**, **Start batch** (needs **Batch code**), **Mark ready**, **Mark delivered**, **Cancel and refund**, **Authorize reprint**, **Refund defect**.

**What happens next:** "Print order updated." **Common errors:** "Select a print order."; "Enter a batch code." for start batch.

[[shot:printing-admin-manage|Printing Manage tab with Create draft edition, Apply edition status, Apply order action, Record shipment, and Download batch CSV forms|Manage editions, production states, shipments, and batch exports from the Manage tab.]]

### Record a shipment

1. In **Record shipment**, choose a **Ready** or **Delivered** order, enter **Carrier** and **Tracking number**, and optionally **External order reference**.
2. Press **Record shipment**.

**What happens next:** "Shipment recorded." **Common errors:** "Select a ready or delivered print order."; "Enter the carrier and tracking number."

### Download a batch CSV

Enter a **Batch code** and press **Download batch CSV**. The CSV contains the orders in that production batch. **Common error:** "Enter a batch code to export."

## Related tasks

- [Archive](archive.html) for the digital cards that print editions are based on.
- [Treasury](treasury.html) for other club shop orders.
- [Wallet](wallet.html) for DC balances.
- [Glossary](glossary.html) for **Edition**, **Batch**, **Prepress**, and **Defect**.
