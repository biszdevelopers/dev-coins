---
title: Money, treasury, printing, and assets
description: Staff guide for shop inventory, shop orders and disputes, procurement budget and purchase proposals, printing editions and production, and asset inventory, valuations, acquisitions, auctions, lifecycle, and disposal.
section: Money
order: 50
---

# Money, treasury, printing, and assets

This page covers the money-side administration screens: **Treasury** (Manage shop, Budget, Procurement, and resolving shop orders and requests), **Printing** (Manage editions, orders, shipments, batch export), and **Assets** (inventory, valuations, acquisitions, auctions, lifecycle events, and disposal).

**Who can read this page:** ADMIN, AUDITOR, TREASURY_ADMIN. **Who can perform the actions:** the app enforces each action separately. Treasury administrator tabs require **ADMIN** or **MARKET_ADMIN**; printing management requires **ADMIN** or **MARKET_ADMIN**; asset additions, valuations, acquisitions, auctions, lifecycle, and disposal follow the role rules noted below. Auditors read records and may not change them; treasury administrators without the in-app role for a control should ask an administrator to perform it.

[[shot:admin-treasury-shop|Treasury Manage shop tab with List item and Withdraw listing forms and the inventory listing table|Manage shop lists real assets for DC, shows available and reserved quantities, and withdraws listings.]]

## Treasury: manage shop inventory (ADMIN, MARKET_ADMIN)

1. Open **Treasury** and choose the **Manage shop** tab.
2. In **Manage shop inventory**, choose the **Asset**, enter **Shop title**, **Description**, **Condition**, **Price in DC**, and **Quantity** (at least 1).
3. Press **List item**.
4. To remove an active listing, choose it under **Active listing** and press **Withdraw listing** (confirm **Withdraw listing**).
5. Review the table: **Listing**, **Price**, **Available**, **Reserved**.

**What happens next:** "Item listed." or "Listing withdrawn." Listed items appear on the member **Shop** tab. **Common errors:** "Enter an asset, title, price, and quantity."; "Select a listing."; a positive DC price is required.

[[video:admin-treasury-shop|List and withdraw club shop inventory]]

## Treasury: shop orders and disputes (ADMIN, MARKET_ADMIN)

1. Open **Treasury → My orders** to see all member shop orders: **Item**, **Quantity**, **Total**, **Status**, **Created**, **Actions**.
2. Members confirm delivery or cancel their own **Reserved** orders. If a member opens a **Dispute**, administrators and market administrators see **Refund** and **Complete delivery** on the disputed order.
3. Press **Refund** (confirm **Refund buyer**) to return the DC and close the order, or **Complete delivery** (confirm **Complete delivery**) when the item was delivered. You may add a **Resolution note**.
4. Review **Requests** and press **Decide** (confirm **Accept request**) or **Decline** (confirm **Decline request**) on open member procurement requests.

**What happens next:** "Disputed order refunded.", "Disputed order completed.", or the request status changes to **Accepted** or **Declined**. **Common errors:** "Could not load orders."; "Could not load requests."; cancelling the confirmation dialog leaves the record unchanged.

[[shot:admin-treasury-orders|Treasury My orders tab showing member orders and Refund / Complete delivery actions on a disputed order|Resolve disputed shop orders with a refund or by completing delivery; record a resolution note when useful.]]

## Treasury: budget (read-only)

Open **Treasury → Budget** to read **Procurement budget** rows: **Category**, **Budget**, **Committed**, **Spent**, **Remaining**, and **Total remaining**. The per-category budget comes from the organization settings and the category definitions; actual amounts update as procurement proposals are approved, ordered, and received. No edits happen on this tab.

[[shot:admin-treasury-budget|Treasury Budget tab with categories and Budget, Committed, Spent, Remaining USD columns|The budget tab is read-only and shows committed, spent, and remaining USD by category.]]

[[video:admin-budget|Read the procurement budget]]

## Treasury: procurement (ADMIN, MARKET_ADMIN)

1. Open **Treasury → Procurement**.
2. **Add supplier:** enter **Supplier name** and **Contact**; press **Add supplier**.
3. **Submit proposal:** choose **Category** (Equipment and electronics, Books and learning materials, Everyday stationery, Member-requested goods, Future physical collectibles, Contingencies), optional **Supplier**, **Item**, **Description**, **Quantity**, and **Estimated USD cost**; press **Submit proposal**.
4. **Apply action:** choose the **Procurement** proposal and **Action**:
   - **Approve** — optional **Reason** in the form.
   - **Mark ordered** — no extra details.
   - **Receive** — enter **Actual USD cost** and **Receipt reference** (both required).
   - **Cancel** — enter a **Reason** (at least 3 characters).
   Press **Apply action**.
5. Read the proposals table: **Item**, **Category**, **Supplier**, **Quantity**, **Estimate**, **Status**.

**What happens next:** "Supplier recorded.", "Procurement proposal submitted.", or "Procurement updated." Received items create or update inventory that can then be listed in the shop. **Common errors:** "Enter a supplier name."; "Enter an item, positive quantity, and estimated cost."; "Select a procurement proposal."; "Enter the actual cost and receipt reference."; "Enter a cancellation reason."; the server rejects actions that skip a step (for example receiving before ordering) or exceed the category budget.

[[shot:admin-treasury-procurement|Treasury Procurement tab with Add supplier, Submit proposal, Apply action forms and proposals table|Procurement records suppliers, approvals, orders, receipts, and cancellations against the USD budget.]]

[[video:admin-procurement|Record a supplier, submit a proposal, and receive an order]]

## Printing: manage editions and orders (ADMIN, MARKET_ADMIN)

1. Open **Printing → Manage**.
2. **Create draft edition:** choose a print-eligible **Card**, enter **Edition code**, **Edition name**, **Price in DC**, **Quantity limit** (default 20), press **Create draft edition**.
3. **Apply edition status:** choose **Edition**, choose **Status** (**Activate production**, **Pause**, **Retire**), enter **Authorization reference** (required for activation), press **Apply edition status**.
4. **Apply order action:** choose **Order**, choose **Action** (**Approve**, **Start batch**, **Mark ready**, **Mark delivered**, **Cancel and refund**, **Authorize reprint**, **Refund defect**), enter **Batch code** (for start batch) and **Resolution note** as needed, press **Apply order action**.
5. **Record shipment:** choose a ready or delivered **Order**, enter **Carrier** and **Tracking number**, optional **External order reference**, press **Record shipment**.
6. **Download batch CSV:** enter **Batch code** and press **Download batch CSV** to export the orders in that batch as CSV.

**What happens next:** "Draft print edition created.", "Edition status updated.", "Print order updated.", "Shipment recorded.", or a CSV file downloads. **Common errors:** "Enter a card, code, name, price, and limit."; "Select an edition."; "Enter a batch code."; "Select a ready or delivered print order."; "Enter the carrier and tracking number."; "Select a print order."; "Enter a batch code to export."

[[shot:admin-printing-manage|Printing Manage tab with edition, status, order action, shipment, and batch export forms|Printing management covers editions, production batches, shipments, and batch exports.]]

[[video:admin-printing|Manage print editions and order production]]

## Assets: inventory, valuations, acquisitions, auctions, lifecycle, disposal

Open **Assets** from **Money**. The controls you see depend on your role:

- **Add an asset (DMC_MEMBER, ADMIN):** fill **Name**, **Description**, **Category**, **Condition grade**, **Quantity**, **Custodian**, **Location**, **Fair market value** (USD), press **Add asset**. **Common errors:** "Enter an asset name."; "Enter a category."; "Enter a whole number greater than zero."; "Enter an amount in USD."
- **Record a valuation (DMC_MEMBER, EVALUATOR):** select the asset in **Inventory**, fill **Value in USD**, **Method** (up to 50 characters), **Condition grade**, **Evidence**, press **Save valuation**. **Common errors:** "Enter a valuation method."; "Enter evidence."
- **Acquire an asset (DMC_MEMBER):** needs an approved ASSET_ACQUISITION proposal. Fill **Seller username**, **Approved acquisition proposal**, asset fields, **USD value**, **Haircut** (0-5000 bps, default 1000), optional **Procurement purchase (draws on the procurement budget)**, **Evidence**, press **Acquire asset**. **Common errors:** "Select an approved acquisition proposal."; "Haircut must be between 0 and 5000 basis points."; "Enter a seller username."
- **Create an auction (DMC_MEMBER):** choose an eligible single-quantity club-owned asset, enter **Reserve price**, **Minimum increment**, **Ends at** (at least five minutes in the future), press **Create auction**. **Close auction** on an open auction requires DMC_MEMBER or MARKET_ADMIN. Resolving a pending-receipt dispute requires ADMIN or DMC_MEMBER and cannot be done by the winner.
- **Asset lifecycle (ADMIN, MARKET_ADMIN):** choose **Asset** and **Event** (**Inspection**, **Custody transfer**, **Condition change**, **Damage**, **Loss**, **Reconciliation**, **Depreciation**), fill **Note**, **Evidence note**, and relevant fields (**New custodian**, **New location**, **New condition**, **Lost quantity**, **Counted quantity**, **Value delta in USD cents**), press **Record event**.
- **Disposal (ADMIN, MARKET_ADMIN propose; ADMIN approves):** enter **Disposal reason** (at least 20 characters) and **Expected proceeds in USD cents**, press **Propose disposal**. On a **Proposed** disposal an administrator presses **Approve** or **Reject** and enters a decision note of at least 10 characters.

**What happens next:** "Asset added.", "Valuation recorded.", "Asset acquired.", "Auction created.", "Lifecycle event recorded.", "Disposal proposed.", or "Disposal decision recorded." The asset's status and quantity update across inventory, shop listings, and auctions. **Common errors:** "Select an asset."; "Enter a disposal reason of at least 20 characters."; "Decision note (at least 10 characters)."

[[shot:admin-assets-add|Assets page Add an asset form with Name, Description, Category, Condition grade, Quantity, Custodian, Location, Fair market value, and Add asset|Adding an asset creates the inventory record that valuations, shop listings, and auctions reference.]]

[[shot:admin-assets-lifecycle|Assets page Asset lifecycle panel with event fields, Record event, Propose disposal, and disposal proposals|Lifecycle events record inspections, custody, condition, damage, loss, reconciliation, and depreciation; disposal needs a second administrator.]]

## Related guide pages

- [Records, disclosures, and audit](records.html) for audit entries about money actions.
- [System settings and content tools](system.html) for the procurement budget setting and thresholds.
- [Roles and permissions](roles.html) for which roles can act.
