# Service marketplace

Members can offer educational and technical services. A listing states its
scope, deliverable, price, and completion conditions. Payment settles in DC
through an escrow hold and never enters the commodity-based DCPI.

## Prohibited work

A provider must attest that the service does not complete graded schoolwork and
does not involve unsafe conduct, harassment, or inappropriate work. The
attestation is stored with the listing and cannot be skipped. The attestation is
a policy control, not proof; reports and disputes remain available.

## Lifecycle

```
OPEN -> ACCEPTED -> COMPLETED
 |          |
 |          +--> DISPUTED -> COMPLETED (release) or CANCELLED (refund)
 |
 +--> CANCELLED (provider, before an order)
```

1. A member publishes a listing with its price and conditions.
2. A different member orders it. DC moves from the buyer to the escrow wallet.
3. The provider marks it delivered.
4. The buyer confirms completion; escrow releases to the provider.
5. Either party can open a dispute with a reason of at least 20 characters.
6. An administrator or evaluator resolves the dispute by releasing or refunding
   the escrow. An auditor can read the queue but cannot resolve it.

Self-ordering, double acceptance, and resolution by a party are rejected.
Audit events record creation, orders, delivery, disputes, release, and refunds.

## API

| Method | Path | Purpose |
|---|---|---|
| GET/POST | `/services/listings` | Browse or publish a listing |
| POST | `/services/listings/{id}/cancel` | Provider cancels an open listing |
| POST | `/services/listings/{id}/orders` | Buyer orders and funds escrow |
| GET | `/services/orders` | Own orders, or all for reviewers |
| POST | `/services/orders/{id}/deliver` | Provider marks delivery |
| POST | `/services/orders/{id}/complete` | Buyer releases escrow |
| POST | `/services/orders/{id}/dispute` | Buyer or provider opens a dispute |
| POST | `/services/orders/{id}/resolve` | Reviewer releases or refunds |

## Limits

There is no automatic matching, scheduling, or external payment processor. The
service is a club-internal DC marketplace with human dispute resolution.
