---
title: Assets
description: View club inventory and valuations, bid in asset auctions, confirm receipt, and use council and administrator tools for adding, valuing, acquiring, auctioning, and tracking assets.
section: Money
order: 100
---

# Assets

Assets tracks the club's physical inventory, its USD fair-market valuations, acquisitions, and asset auctions. Auctions let members bid DC for single-quantity club-owned items.

**Who this is for:** every signed-in member can view inventory and participate in auctions when the auction feature is enabled. DMC members can add assets, record valuations, acquire assets, create auctions, and bid. Administrators and market administrators can record lifecycle events, propose disposals, and close auctions. **Before you start:** sign in. To bid you need enough DC to cover the bid.

[[shot:assets-overview|Assets and auctions page with Inventory table, asset detail, Auctions table, and bid panel|Inventory lists club assets with category, condition, quantity, status, fair value, and custodian.]]

## Inspect inventory and valuations

1. Open **Assets** from **Money**.
2. In **Inventory**, the table lists **Name**, **Category**, **Condition**, **Quantity**, **Status**, **Fair value**, **Custodian**, and a **Select** button. The first asset opens automatically.
3. Press **Select** on another asset to view its description and the line "Fair market value: $... | Acquisition cost: $...".
4. Evaluators and DMC members can record a new valuation under **Record a valuation**: enter **Value in USD**, **Method** (up to 50 characters, for example "comparable sales"), **Condition grade**, and **Evidence**, then press **Save valuation**.

**What happens next:** "Valuation recorded." The asset's fair market value updates in the table. **Common errors:** "Enter an amount in USD."; "Enter a valuation method."; "Enter evidence."; condition grades are **NEW**, **LIKE_NEW**, **USED_EXCELLENT**, **USED_GOOD**, **USED_FAIR**, **FOR_PARTS**.

[[shot:assets-valuation-form|Record a valuation form with Value in USD, Method, Condition grade, Evidence, and Save valuation|DMC members and evaluators record valuations with a method and evidence.]]

## Bid in an auction

1. Scroll to **Auctions** and press **Select** on an auction in the table (**Asset**, **Reserve**, **Minimum increment**, **Ends**, **Status**, **Winning bid**).
2. Read the auction detail: status, reserve, minimum increment, end time, current winning bid, asset details, and the **Bids** table (**Amount**, **Bidder**, **Created**, **Status**).
3. If the auction is **OPEN**, enter a **Bid amount** in DC and press **Place bid**.

**What happens next:** "Bid placed." The bids table updates with your bid and the previous leading bidder is released. **Common errors:** "Enter an amount in DC." / "Amount must be greater than zero."; bids below the reserve or below the minimum increment above the current bid are rejected by the server.

[[shot:assets-bid-form|Open auction detail with Bids table and Place a bid form|Enter a bid at or above the reserve and the minimum increment.]]

[[shot:assets-bid-result|Auction detail after a bid with the new bid in the Bids table|The Bids table shows each bid, bidder, time, and status.]]

[[video:assets-auction-bid|Bid in an asset auction]]

## Winner and dispute actions

- When an auction ends with a winner it moves to **PENDING_RECEIPT**. The winner sees **Confirm receipt**; confirming settles the auction and transfers the asset.
- The winner can instead enter a **Dispute reason** and press **Open dispute**.
- A DMC member or administrator who is not the winner sees **Resolve dispute** with **Resolution**: **Resolve for buyer (refund and fail auction)** or **Resolve for seller (settle auction)**, plus required **Resolution notes**.
- DMC members and market administrators can press **Close auction** on an **OPEN** auction to end it early (confirm first).

**What happens next:** "Auction settled.", "Dispute opened.", "Dispute resolved.", or "Auction closed." **Common errors:** "Enter a dispute reason."; "Resolution notes are required." A dispute cannot be resolved by the winner.

## DMC member tools: add, acquire, and auction assets

### Add an asset

1. In **Add an asset**, enter **Name**, **Description**, **Category**, **Condition grade**, **Quantity** (whole number), **Custodian**, **Location**, and **Fair market value** in USD.
2. Press **Add asset**. **What happens next:** "Asset added." It appears in Inventory with status set by the server.

### Acquire an asset

1. Create and approve an ASSET_ACQUISITION proposal first (see [Governance](governance.html)).
2. In **Acquire an asset**, enter **Seller username**, choose the **Approved acquisition proposal**, and fill **Asset name**, **Category**, **Condition grade**, **Quantity**, **Custodian**, **Location**, **USD value** (before haircut), **Haircut** in basis points (0-5000, default 1000 = 10%), optionally tick **Procurement purchase (draws on the procurement budget)**, and **Evidence**.
3. Press **Acquire asset**.

**What happens next:** "Asset acquired." The seller is paid in DC, the asset joins Inventory, and the haircut reduces the recognized value. **Common errors:** "Select an approved acquisition proposal."; "Haircut must be between 0 and 5000 basis points."; "Enter evidence."; "Enter a seller username."

[[shot:assets-acquire-form|Acquire an asset form with Seller username, Approved acquisition proposal, asset fields, USD value, Haircut, Procurement purchase, Evidence, and Acquire asset|Acquisitions need an approved proposal, a haircut, and evidence.]]

### Create an auction

1. In **Create an auction**, choose an eligible **Asset** (single-quantity, club-owned, in-inventory item), enter **Reserve price**, **Minimum increment** (default 1.00), and **Ends at** (at least five minutes in the future).
2. Press **Create auction**. **What happens next:** "Auction created." It appears in the **Auctions** table.

[[shot:assets-lifecycle-form|Asset lifecycle panel with event fields, Record event, Propose disposal, and disposal proposals table|Lifecycle events record inspections, custody, condition, damage, loss, reconciliation, and depreciation.]]

## Asset lifecycle and disposal (administrators and market administrators)

1. In **Asset lifecycle**, choose the **Asset** and an **Event**: **Inspection**, **Custody transfer**, **Condition change**, **Damage**, **Loss**, **Reconciliation**, **Depreciation**. Fill **Note**, **Evidence note**, and any fields relevant to the event: **New custodian**, **New location**, **New condition**, **Lost quantity**, **Counted quantity**, **Value delta in USD cents**. Press **Record event**.
2. To dispose of an asset, enter a **Disposal reason** (at least 20 characters) and **Expected proceeds in USD cents**, then press **Propose disposal**.
3. Disposal proposals appear below; an administrator (not the proposer alone) presses **Approve** or **Reject** and enters a decision note of at least 10 characters.

**What happens next:** "Lifecycle event recorded.", "Disposal proposed.", or "Disposal decision recorded." The event table lists **Event**, **Note**, **Result**, **Quantity**, **Value cents**, **Actor**, and **When**. **Common errors:** "Select an asset."; "Enter a disposal reason of at least 20 characters."; "Decision note (at least 10 characters)."

## Related tasks

- [Governance](governance.html) for ASSET_ACQUISITION proposals.
- [Treasury](treasury.html) for listing assets in the shop and the USD procurement budget.
- [Evidence](evidence.html) for valuation files.
- [Glossary](glossary.html) for **Haircut**, **Custodian**, **Reserve price**, **Fair market value**, and **Disposal**.
