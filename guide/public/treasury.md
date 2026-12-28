---
title: Treasury
description: Order club shop items with DC, confirm or cancel orders, open a dispute, submit a procurement request, and use the administrator tabs for budget, procurement, and shop inventory.
section: Money
order: 70
---

# Treasury

The Treasury page runs the club shop. Members buy real club inventory with DC; administrators list items, record the separate USD procurement budget, and manage suppliers and purchase proposals.

**Who this is for:** every signed-in member can use **Shop**, **My orders**, and **Requests**. Administrators and market administrators also see **Budget**, **Procurement**, and **Manage shop**. **Before you start:** sign in and have enough DC for an order.

[[shot:treasury-overview|Treasury page with Shop tab, Club shop table, and Item, Quantity, Place order form|The Shop tab lists items, condition, DC price, and available quantity.]]

## Order from the club shop

1. Open **Treasury** from **Money**; the **Shop** tab opens first.
2. Read the **Club shop** table: **Item**, **Description**, **Condition**, **Price**, **Available**. Available is stock minus reserved units.
3. In the order form choose the **Item** and enter a **Quantity** of at least 1.
4. Press **Place order**.

**What happens next:** the notice says "Order reserved and DC transferred." The order appears under **My orders** with status **Reserved**, and stock is reserved for you. You then confirm delivery or cancel for a refund.

[[video:treasury-shop-order|Order an item from the club shop]]

**Common errors:** "The shop has no item selected." — the shop has no items. "Enter a positive quantity." — quantity must be 1 or more. If the server rejects the order, stock may have run out or your DC balance is too low.

## Confirm, cancel, or dispute an order

1. Open the **My orders** tab.
2. Find your order in the **Shop orders** table: **Item**, **Quantity**, **Total**, **Status**, **Created**, **Actions**.
3. While the order is **Reserved**:
   - Press **Confirm delivery** and confirm to complete the order and release the payment to the club.
   - Press **Cancel** and confirm to cancel and refund the DC.
   - Press **Dispute** if there is a delivery problem. Describe the problem in **What went wrong** (at least 3 characters) and submit.
4. Wait for treasury staff to resolve a disputed order.

**What happens next:** "Delivery confirmed.", "Order cancelled and DC refunded.", or "Dispute opened for treasury review." The order status changes to **Completed**, **Cancelled**, or **Disputed**.

[[shot:treasury-order-result|My orders tab showing a Reserved order with Confirm delivery, Cancel, and Dispute buttons|Reserved orders can be confirmed, cancelled for a refund, or disputed.]]

**Common errors:** buttons disappear once the order is no longer **Reserved**. A dispute needs a short description; cancelling the prompt does nothing.

## Submit a procurement request

Use this to suggest an item the club should buy.

1. Open the **Requests** tab.
2. In **Member procurement requests**, enter the **Item**, explain **Why it helps**, and optionally give an **Estimated USD cost**.
3. Press **Submit request**.

**What happens next:** "Request submitted." Your request appears in the table with status **Open**; a treasurer or administrator can **Decide** (accept) or **Decline** it. **Common errors:** "Enter an item." / "Item must be 200 characters or fewer." An invalid estimate is treated as zero.

[[shot:treasury-request-form|Member procurement requests tab with Item, Why it helps, Estimated USD cost, and Submit request|Requests record what the club should buy and why; acceptance adds it to planning.]]

## Administrator: resolve disputes and decide requests

- On **My orders**, **Disputed** orders show **Refund** and **Complete delivery** for administrators. Confirm the dialog, optionally add a **Resolution note**, and the order becomes **Refunded** or **Completed**.
- On **Requests**, **Open** requests show **Decide** and **Decline**. **Decide** opens "Accept this request?" with confirm button **Accept request** (adds it to planning). **Decline** opens "Decline this request?" with confirm button **Decline request**.

## Administrator: budget and procurement

1. Open the **Budget** tab to read **Procurement budget** rows: **Category**, **Budget**, **Committed**, **Spent**, **Remaining**, plus **Total remaining**. It is read-only.
2. Open the **Procurement** tab.
3. **Add supplier:** enter **Supplier name** and **Contact**, press **Add supplier**.
4. **Submit proposal:** choose **Category** (Equipment and electronics, Books and learning materials, Everyday stationery, Member-requested goods, Future physical collectibles, Contingencies), optional **Supplier**, **Item**, **Description**, **Quantity**, and **Estimated USD cost**. Press **Submit proposal**.
5. **Apply action:** choose the **Procurement** proposal and an **Action**:
   - **Approve** — optional **Reason**.
   - **Mark ordered** — no extra fields.
   - **Receive** — enter **Actual USD cost** and **Receipt reference** (both required).
   - **Cancel** — enter a **Reason** (at least 3 characters).
   Press **Apply action**.

**What happens next:** "Supplier recorded.", "Procurement proposal submitted.", or "Procurement updated." Received items can then be listed in the shop. **Common errors:** "Enter a supplier name."; "Enter an item, positive quantity, and estimated cost."; "Enter the actual cost and receipt reference."; "Enter a cancellation reason."

[[shot:treasury-admin-procurement|Procurement tab with Add supplier, Submit proposal, and Apply action forms above the proposals table|Procurement tracks suppliers, proposals, approvals, receipts, and budget commitments.]]

## Administrator: manage shop inventory

1. Open the **Manage shop** tab.
2. To list stock, in **Manage shop inventory** choose the **Asset**, enter **Shop title**, **Description**, **Condition**, **Price in DC**, and **Quantity**, then press **List item**.
3. To remove a listing, choose the **Active listing** and press **Withdraw listing** (confirm).
4. The table below shows **Listing**, **Price**, **Available**, and **Reserved**.

**What happens next:** "Item listed." or "Listing withdrawn." **Common errors:** "Enter an asset, title, price, and quantity."; "Select a listing."; a valid positive DC price is required.

[[shot:treasury-admin-manage|Manage shop tab with List item and Withdraw listing forms and the inventory table|Administrators list real assets in the shop and withdraw listings.]]

## Related tasks

- [Markets](markets.html) for the exchange order book.
- [Assets](assets.html) to add or value the inventory listed here.
- [Printing](printing.html) for physical card editions and orders.
- [Glossary](glossary.html) for **Escrow**, **Reserved**, **Procurement**, and **Budget**.
