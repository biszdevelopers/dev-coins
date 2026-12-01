# DCMS HTTP API

Version prefix: `/api/v1`. All responses are JSON. The browser interface is a
same-origin client; there is no wildcard CORS.

## Conventions

- Money is always an integer number of DC minor units. `1 DC = 100`.
  A field named `amount` with value `1250` means `12.50 DC`.
- USD valuations are integer USD cents (`50000` means `$500.00`).
- Timestamps are UTC ISO-8601 strings, for example
  `2026-11-30T12:00:00.000Z`.
- List endpoints accept `limit` (1-200, default 50) and `offset` and return
  `{ "items": [...], "total": <number> }` where noted.
- Errors use:

```json
{
  "error": {
    "code": "INSUFFICIENT_FUNDS",
    "message": "A wallet has insufficient funds",
    "details": {}
  }
}
```

Status codes: `400` validation, `401` no/expired session, `403` forbidden or
CSRF failure, `404` not found, `409` conflict/duplicate, `413` body too large,
`415` non-JSON content type, `422` business-rule failure, `429` throttled,
`500` internal failure.

## Authentication and CSRF

- `POST /api/v1/auth/login` sets an `HttpOnly`, `SameSite=Strict` session
  cookie and returns a CSRF token.
- Send the token in `X-CSRF-Token` on every state-changing request (`POST`,
  `PUT`, `PATCH`, `DELETE`) except login.
- The session token is never stored by JavaScript.
- If MFA is enabled, login also requires a six-digit TOTP `code`.
- Money-moving and governance actions performed by DMC members require MFA to
  be enabled.
- Responses are `Cache-Control: no-store`.

## Idempotency

Transfers, order placement and auction bids require an `Idempotency-Key`
header (8-128 characters). Replaying the same key for the same member, scope
and operation returns the original resource rather than performing the
operation twice. A concurrent replay returns `409 IDEMPOTENCY_IN_PROGRESS`.

## Roles

`MEMBER`, `ADMIN`, `DMC_MEMBER`, `EVALUATOR`, `MARKET_ADMIN`,
`BOUNTY_REVIEWER`, `AUDITOR`. Marketplace and bounty administration never
convey monetary authority. Only `DMC_MEMBER` can authorise issuance or
retirement.

## Endpoints

### Authentication

| Method | Path | Description |
|---|---|---|
| POST | `/auth/login` | `{username,password,code?}`; sets session cookie |
| POST | `/auth/logout` | Ends the current session |
| GET | `/auth/me` | Current member, roles, organisation, CSRF token |
| POST | `/auth/password` | Change own password |
| POST | `/auth/mfa/enroll` | Create an unconfirmed TOTP secret |
| POST | `/auth/mfa/confirm` | Confirm TOTP with `{code}` |
| POST | `/auth/mfa/disable` | Disable TOTP with `{code}` |

### Members and wallets

| Method | Path | Description |
|---|---|---|
| GET | `/members` | Member directory (privileged roles) |
| POST | `/members` | Create member (`ADMIN`) |
| GET | `/wallets` | Own wallet, or `?member_username=` for privileged roles |
| GET | `/wallets/{id}/transactions` | Wallet statement, paginated |
| GET | `/transactions/{id}` | Transaction and its entries (parties/privileged) |
| POST | `/transfers` | Member-to-member DC transfer |
| GET | `/disclosures` | Public claims and disclosures |
| POST | `/disclosures` | Publish a versioned disclosure (`ADMIN`) |
| POST | `/complaints` | File a complaint |
| GET | `/complaints` | Complaint register (`ADMIN`/`EVALUATOR`/`AUDITOR`) |
| POST | `/complaints/{id}/resolve` | Resolve a complaint (`ADMIN`) |

### Monetary governance

| Method | Path | Description |
|---|---|---|
| GET | `/governance/proposals` | List proposals |
| GET | `/governance/proposals/{id}` | Proposal, votes, tally, thresholds |
| POST | `/governance/proposals` | Create proposal (`DMC_MEMBER` + MFA) |
| POST | `/governance/proposals/{id}/votes` | Vote (`DMC_MEMBER` + MFA) |
| POST | `/governance/proposals/{id}/cancel` | Cancel an open proposal |
| GET | `/governance/thresholds` | Current settings and DMC composition |

Proposal kinds: `ISSUANCE`, `ISSUANCE_ENVELOPE`, `RETIREMENT`,
`ASSET_ACQUISITION`. Categories: `GENESIS`, `EDUCATIONAL_REWARD`,
`PROJECT_CONTRIBUTION`, `ASSET_ACQUISITION`, `MONETARY_POLICY`, `RETIREMENT`,
`EXTRAORDINARY`.

When a vote reaches quorum and the configured threshold, the proposal is
executed in the same database transaction as the vote. Issuance credits the
approved recipient from the issuance-control account. Retirement debits the
treasury into the retirement-control account. Envelopes become approved
spending limits and do not create DC until a reward grant is accepted.

### Educational rewards

| Method | Path | Description |
|---|---|---|
| GET | `/bounties` | List bounties |
| GET | `/bounties/{id}` | Bounty, reviewer, submissions visible to caller |
| POST | `/bounties` | Create bounty (`BOUNTY_REVIEWER`/`ADMIN`) |
| POST | `/bounties/{id}/claim` | Claim an open bounty |
| POST | `/bounties/{id}/submissions` | Submit work |
| POST | `/submissions/{id}/reviews` | Review/accept/reject; accepted work grants DC |
| GET | `/rewards` | Reward grants visible to caller |

### Markets

| Method | Path | Description |
|---|---|---|
| GET | `/markets` | Market list and last/best prices |
| GET | `/markets/{id}/book` | Aggregated bids and asks |
| GET | `/markets/{id}/trades` | Recent executions |
| GET | `/markets/{id}/holdings` | Caller's commodity holdings |
| GET | `/orders?mine=1` | Caller's orders |
| POST | `/orders` | Place a limit order; partially fills immediately |
| DELETE | `/orders/{id}` | Cancel and refund remainder |
| POST | `/markets/{id}/treasury-orders` | Treasury sell order (`MARKET_ADMIN`/`DMC`) |
| POST | `/markets/{id}/allocations` | Allocate club stock to a member |
| GET | `/trades/{id}` | Trade detail (parties/privileged) |

Orders have `side` `BUY` or `SELL`, a positive integer `price` in DC minor
units per unit, and a positive integer `quantity`. Market orders are not
supported. Trades execute at the resting order's price with price-time
priority. A member never trades with their own resting order.

Buy orders escrow DC immediately. Sell orders reserve commodity holdings
immediately. Cancellations refund only the unfilled remainder.

### Assets and auctions

| Method | Path | Description |
|---|---|---|
| GET | `/assets` | Asset register |
| GET | `/assets/{id}` | Asset detail and valuation history |
| POST | `/assets` | Register club-owned asset |
| POST | `/assets/{id}/valuations` | Record valuation evidence |
| POST | `/assets/acquisitions` | DMC-authorised acquisition and issuance |
| GET | `/inventory` | Inventory aggregates |
| GET | `/auctions` | Auction list |
| GET | `/auctions/{id}` | Auction, asset, bids |
| POST | `/auctions` | Open auction for a club-owned asset |
| POST | `/auctions/{id}/bids` | Bid; escrows the bid amount |
| POST | `/auctions/{id}/close` | Close after the deadline |
| POST | `/auctions/{id}/confirm` | Winner confirms receipt; releases escrow |
| POST | `/auctions/{id}/dispute` | Winner opens a dispute |
| POST | `/auctions/{id}/resolve-dispute` | Resolve a dispute (leadership/DMC) |

Acquisition calculation:

```
DC minor units = round(USD cents * (10000 - haircut_bps) * 100
                       / (10000 * reference USD cents per DC))
```

The reference comes from a non-stale index snapshot if available, otherwise
from the DMC-approved opening valuation. Procurement spending cannot exceed
the configured USD budget.

### Index and reports

| Method | Path | Description |
|---|---|---|
| GET | `/index` | Latest indicative purchasing-power snapshot |
| GET | `/index/history` | Snapshot history |
| GET | `/index/baskets` | Basket versions |
| POST | `/index/baskets` | Create basket version (`DMC`) |
| POST | `/index/snapshots` | Compute and persist a snapshot (privileged) |
| GET | `/reports/supply` | Supply, retirement and reconciliation |
| GET | `/reports/analytics` | Velocity, concentration, market, inventory |
| GET | `/reports/audit` | Audit events and chain verification |
| GET | `/audit/verify` | Verify the audit hash chain |
| GET | `/public/stats` | Public aggregate statistics |
| GET | `/health` | Liveness and database connectivity |

The index is an indicative reference derived from settled transactions and
documented USD valuations. It is not a cash conversion rate, a redemption
promise, or a claim of guaranteed purchasing power. When the configured
minimum observations are not met, the previous verified value is preserved,
marked stale, and the observation counts are reported. Synthetic, self, gift
or uncompleted transactions are never used as price observations.

## Data visibility

- Public: aggregate statistics and disclosures only.
- Members: own balances, own transactions, own submissions, market data.
- Trading parties: their own trades and escrow states.
- Marketplace administrators: marketplace operations.
- DMC and evaluators: monetary records and read-only audit access.
- Auditors: read-only financial and governance history.
- No response exposes password hashes, MFA secrets, session tokens or another
  organisation's data.

## OpenAPI

A machine-readable description is maintained in `docs/api/openapi.yaml`.
