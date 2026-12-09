# Physical printing and fulfillment

Physical cards are an optional production and fulfillment service. Digital
ownership is unaffected. The production path is implemented but stays off until
an administrator records a production authorization for an edition.

## Print definitions

An edition references a print-eligible Archive card and records the production
specification:

| Property | Value |
|---|---|
| Trimmed size | 63 x 88 mm |
| Bleed | 3 mm |
| Orientation | Portrait |
| Raster master | At least 300 DPI |
| Design payload | JSON metadata and artwork reference |
| Verification | Optional official reference in the design payload |

At 300 DPI the trimmed raster area is roughly 744 x 1,039 pixels. The service
rejects a design that does not use the required trim, bleed, orientation, or a
minimum 300 DPI. It does not render or convert artwork.

## Edition lifecycle

```
DRAFT -> ACTIVE -> PAUSED -> ACTIVE
   \         \        \
    +---------+--------+--> RETIRED
```

Creating an edition is a draft operation. Activation requires a session MFA
proof and a recorded authorization reference. The physical-production feature
is never silently enabled for an edition. Retired editions cannot be reopened.

## Order lifecycle

```
SUBMITTED -> APPROVED -> IN_PRODUCTION -> READY -> DELIVERED
     |           |                                    |
     +-----------+--> REFUNDED                        +--> REPRINT_REQUESTED
                                                             |
                                                       REPRINT or REFUND
```

The member pays the DC price at submission. Treasury approval requires MFA.
The treasury records a batch code when production starts. A delivered card can
be reported defective; treasury can authorize a reprint or refund the payment.
Buyers may cancel only a submitted order; treasury may cancel a submitted or
approved order. Production and delivered orders cannot be cancelled by the
buyer.

Orders record the delivery address, which is private operational data. The
current API stores it in the order row; production staff should treat it as
personal data and apply the retention policy.

## API

| Method | Path | Purpose |
|---|---|---|
| GET/POST | `/print/editions` | Browse active editions, or create a draft (treasury) |
| POST | `/print/editions/{id}/status` | Activate, pause, or retire |
| GET | `/print/orders` | Own orders, or all orders for treasury |
| POST | `/print/editions/{id}/orders` | Submit and pay; requires `Idempotency-Key` |
| POST | `/print/orders/{id}/approve` | Treasury approval with MFA |
| POST | `/print/orders/{id}/batch` | Start a production batch |
| POST | `/print/orders/{id}/ready` | Mark ready for delivery |
| POST | `/print/orders/{id}/shipment` | Record carrier, tracking number, and external reference |
| GET | `/print/batches/{batch}/export` | Download the production-batch CSV |
| POST | `/print/orders/{id}/deliver` | Record delivery |
| POST | `/print/orders/{id}/cancel` | Cancel and refund |
| POST | `/print/orders/{id}/reprint` | Buyer reports a defect |
| POST | `/print/orders/{id}/resolve` | Treasury reprints or refunds |

## Vendor and carrier handoff

A batch can be exported as CSV with order, edition, card, quantity, recipient,
address, carrier, tracking number, external reference, and status. Shipment
details are recorded per order after it is ready. The export is the handoff to a
selected vendor; a vendor-specific API adapter is not included because no vendor
or contract has been selected.

## Limitations

There is no automatic integration with a print vendor, postal carrier, tax
service, or payment provider. No production order is placed externally. The
service records the workflow and DC settlement; physical execution remains an
operational task.
