# Treasury, procurement, and the shop

The Treasury has two separate ledgers of concern:

- **DC** is the club currency. It is moved by ledger transactions and never
  minted by procurement.
- **USD** is a planning budget for real-world purchases. The initial total is
  $500 across the allocated categories. It is not a promise of inventory or
  value.

## Procurement budget

| Category | Allocation |
|---|---:|
| Equipment and electronics | $150 |
| Books and learning materials | $75 |
| Everyday stationery | $75 |
| Member-requested goods | $75 |
| Future physical collectibles | $25 |
| Contingencies and replenishment | $100 |

The budget summary reports each category's allocation, committed amount,
spent amount, and remaining amount. Approval checks the category's remaining
budget. Received purchases record the actual cost and must not exceed the
approved estimate.

## Procurement flow

```
SUBMITTED -> APPROVED -> ORDERED -> RECEIVED
     |           |           |
     +-----------+-----------+--> CANCELLED
```

- A treasury administrator records suppliers and submits proposals with a
  category, quantity, supplier, and estimated USD cost.
- Approval requires a session MFA proof.
- Marking ordered records that the real-world order was placed. DCMS does not
  contact a merchant.
- Receiving requires the actual cost and a receipt reference. The default
  behaviour creates an `IN_INVENTORY` asset with the received quantity and
  actual cost, completing the inventory chain.
- A cancellation records a reason. Received purchases cannot be cancelled.

The application records real procurement. It does not pretend to place merchant
orders or process payments.

## Member requests

Any member can request an item with an optional estimated USD cost. Treasury
administrators see the demand and accept, decline, or mark it purchased. A
request is demand evidence, not an order or a promise.

## Shop

A shop listing must reference a real in-inventory asset. The listing records
the title, description, condition, DC price, and quantity for sale. Each asset
may have one active listing.

Buying:

1. The member submits a quantity and an idempotency key.
2. The server locks the listing and checks available stock.
3. DC moves from the buyer's wallet to the treasury wallet.
4. The order is `RESERVED` and the quantity is held.

Confirming delivery decrements the listing and asset quantity. When the asset's
remaining quantity reaches zero, ownership transfers to the buyer. Cancelling a
reserved order refunds the DC from the treasury and releases the hold. A buyer
may open a dispute on a reserved order; treasury can resolve it by refund or by
completing delivery. Delivered orders cannot be automatically refunded.

## Asset lifecycle

Treasury administrators can record inspections, custody transfers, condition
changes, damage, loss, depreciation, and physical reconciliation. Each event
preserves the previous and new condition, custodian, location, quantity, and
value; asset history is not erased.

A loss decrements the recorded quantity and marks the asset `LOST` when nothing
remains. Reconciliation replaces the quantity with the physical count.
Depreciation applies a signed USD-cent delta to the fair-market value.

Disposal requires a written reason of at least 20 characters and an independent
administrator with MFA. The proposer cannot authorize their own proposal. An
approved disposal marks the asset `DISPOSED`; a rejection leaves it in
inventory. Historical records remain available.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/treasury/budget` | Category budgets and remaining amounts |
| GET/POST | `/treasury/suppliers` | Supplier records |
| GET/POST | `/treasury/procurement` | List or create proposals |
| GET | `/treasury/procurement/{id}` | Proposal detail |
| POST | `/treasury/procurement/{id}/approve` | Budget-checked approval with MFA |
| POST | `/treasury/procurement/{id}/order` | Mark ordered with MFA |
| POST | `/treasury/procurement/{id}/receive` | Record receipt and inventory with MFA |
| POST | `/treasury/procurement/{id}/cancel` | Cancel with a reason |
| GET/POST | `/treasury/requests` | Member demand |
| POST | `/treasury/requests/{id}/decide` | Accept, decline, or mark purchased |
| GET/POST | `/shop/items` | Browse listings or create one from an asset |
| POST | `/shop/items/{id}/withdraw` | Withdraw an unreserved listing |
| GET | `/shop/orders` | Own orders, or all orders for treasury |
| GET/POST | `/assets/{id}/events` | Asset lifecycle history or a new event |
| GET | `/assets/disposals` | Disposal proposal queue |
| POST | `/assets/{id}/disposals` | Propose disposal |
| POST | `/assets/disposals/{id}/decide` | Approve or reject disposal (`ADMIN` + MFA) |
| POST | `/shop/items/{id}/orders` | Reserve stock and pay DC; requires `Idempotency-Key` |
| POST | `/shop/orders/{id}/confirm` | Confirm delivery and release inventory |
| POST | `/shop/orders/{id}/cancel` | Cancel and refund |
| POST | `/shop/orders/{id}/dispute` | Open a dispute |
| POST | `/shop/orders/{id}/resolve` | Treasury refund or complete a dispute |

## Limitations

Real merchant integration, tax handling, shipping integration, physical
inspection workflows, and automated delivery-provider updates are not included.
The budget is a planning record, not a bank account. Physical goods must exist
before they are listed.
