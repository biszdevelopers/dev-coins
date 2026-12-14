# DCMS HTTP API

Base URL: `http://127.0.0.1:8080/api/v1`. All responses are JSON. The browser
interface is a same-origin client; there is no wildcard CORS.

The normative machine-readable description is the OpenAPI 3.1 document at
[`api/openapi.yaml`](api/openapi.yaml). It contains every registered route,
request body, response schema, and security requirement.

## Conventions

- Money is an integer number of DC minor units. `1 DC = 100`. A field named
  `amount` with value `1250` means `12.50 DC`.
- USD valuations are integer USD cents (`50000` means `$500.00`).
- Timestamps are UTC ISO-8601 strings, for example
  `2026-11-30T12:00:00.000Z`, unless a field description says otherwise.
- `limit` accepts 1-200. Values above 200 are capped; `GET /index/history`
  defaults to 30 and `GET /audit/verify` defaults to 1000 when omitted. `offset`
  is zero-based.
- Endpoints that support pagination return `{ "items": [...], "limit": n,
  "offset": n }`; most also return `total`. Some lists (markets, orders,
  disclosures, baskets, members) return only `items`.
- Errors use:

```json
{
  "error": {
    "code": "INVALID_FIELD",
    "message": "amount must be at least 1",
    "details": {}
  }
}
```

Status codes: `400` validation, `401` no/expired session or failed credentials,
`403` forbidden, CSRF failure, missing session MFA proof, or a separation of
duties/recusal restriction, `404` not found, `409` conflict or duplicate, `413`
body too large, `415` non-JSON content type, `422` business-rule failure, `429`
login or MFA throttling, `500` internal failure, `503` unhealthy service.

## Authentication and CSRF

`POST /auth/login` accepts:

```json
{
  "username": "alice",
  "password": "current password",
  "code": "123456",
  "organization_slug": "developers-club"
}
```

`code` is required only when MFA is enabled. `organization_slug` is optional
when the username is unique; if the same username exists in more than one
organisation and the slug is omitted, login returns
`409 ORGANIZATION_REQUIRED`. Invalid credentials, an invalid TOTP code, or a
missing TOTP code return `401` (the missing-code case is `MFA_REQUIRED` with
`details.mfa_required = true`). Repeated failed attempts for the same client IP
and username return `429`. A TOTP time step can be used only once; a successful
TOTP login marks only that session as MFA-verified.

A successful login sets an `HttpOnly`, `SameSite=Strict` session cookie
(`dcms_session`, or `__Host-dcms_session` when `DCMS_COOKIE_SECURE=true`)
and returns the member, roles, organisation, and a CSRF token. Send the CSRF
token in `X-CSRF-Token` on every state-changing request. Login is the only
unauthenticated state-changing endpoint. `GET /auth/me` returns the same payload
without setting a new cookie.

### MFA

| Method | Path | Description |
|---|---|---|
| POST | `/auth/mfa/enroll` | Begin TOTP enrollment with `{current_password}` |
| POST | `/auth/mfa/confirm` | Confirm with an unused `{code}`; marks this session MFA-verified |
| POST | `/auth/mfa/disable` | Disable with `{current_password, code}` |

MFA state is session-bound. A member with MFA enabled must complete TOTP during
login, or confirm enrollment on the current session, before DMC actions that
require an MFA proof. Enabling or disabling MFA deletes the member's other
sessions. TOTP codes are single-use within the accepted time window. MFA
confirmation and disable attempts are rate-limited and return `429` when
throttled.

Other authentication rules:

- The session token is never exposed to JavaScript.
- Creating or voting on monetary proposals, asset acquisitions, auction
  creation/close/dispute resolution, treasury orders, allocations, and index
  basket/snapshot operations require a session-level MFA proof where noted.
- Logout deletes the session and clears the cookie. Password changes delete the
  member's other sessions.
- Responses from the guarded API handlers are `Cache-Control: no-store` and
  include the usual security headers.

### Registration and recovery

Membership is invitation-based. An administrator issues a single-use invitation
code; the code is returned once and stored only as a SHA-256 hash.

| Method | Path | Description |
|---|---|---|
| POST | `/auth/register` | Public. `{token, username, display_name, password}`; creates the member and the opening position |
| POST | `/auth/recover` | Public. `{token, new_password}`; resets the password, clears MFA when authorized, and revokes sessions |

Registration validates the invitation inside a transaction, creates the member,
adds the requested assignable roles, creates the `MEMBER` wallet, and grants the
exactly-once opening position (200 DC and 300 earned XP). A failed attempt, such
as a duplicate username, does not consume the invitation. Used, revoked, and
expired codes return `410 INVITATION_UNAVAILABLE`.

Administrators issue recovery codes after verifying the member's identity.
Codes expire after 5-1440 minutes, are single use, and can optionally clear MFA.
Sessions are deleted in the same transaction. Registration and recovery are
rate-limited by client IP.

Public endpoints are `POST /auth/login`, `POST /auth/register`,
`POST /auth/recover`, `GET /index`, `GET /index/history`, `GET /public/stats`,
`GET /disclosures`, and `GET /health`.

## Idempotency

The following value-moving endpoints require an `Idempotency-Key` header
(8-128 characters):

- `POST /transfers`
- `POST /orders`
- `POST /assets/acquisitions`
- `POST /auctions`
- `POST /auctions/{id}/bids`
- `POST /markets/{id}/treasury-orders`
- `POST /markets/{id}/allocations`

Replaying the same key for the same member, scope, and operation returns the
original resource instead of performing the operation twice. A concurrent
replay returns `409 IDEMPOTENCY_IN_PROGRESS`.

## Roles

`MEMBER`, `ADMIN`, `DMC_MEMBER`, `EVALUATOR`, `MARKET_ADMIN`,
`BOUNTY_REVIEWER`, `ARCHIVE_ADMIN`, `TREASURY_ADMIN`, `APPEAL_REVIEWER`,
`MODERATOR`, `AUDITOR`. Marketplace, Archive, and bounty administration roles
do not by themselves authorise new issuance; bounty rewards require an approved
issuance envelope. Only `DMC_MEMBER` can authorise issuance or retirement
through governance. Asset acquisitions and XP rate adjustments additionally
require MFA.

## Endpoints

### Authentication

| Method | Path | Description |
|---|---|---|
| POST | `/auth/login` | `{username,password,code?,organization_slug?}`; sets the session cookie |
| POST | `/auth/logout` | Ends the current session |
| GET | `/auth/me` | Current member, roles, organisation, CSRF token |
| POST | `/auth/password` | Change own password (`current_password`, `new_password`) |
| POST | `/auth/mfa/enroll` | `{current_password}`; create an unconfirmed TOTP secret |
| POST | `/auth/mfa/confirm` | `{code}`; confirm TOTP and mark this session MFA-verified |
| POST | `/auth/mfa/disable` | `{current_password, code}`; disable TOTP |
| POST | `/auth/register` | Public. `{token, username, display_name, password}`; redeem an invitation |
| POST | `/auth/recover` | Public. `{token, new_password}`; redeem a recovery code |

### Members and wallets

| Method | Path | Description |
|---|---|---|
| GET | `/members` | Member directory (`ADMIN`/`DMC_MEMBER`/`EVALUATOR`/`AUDITOR`) |
| POST | `/members` | Create member (`ADMIN`); username, display name, password, roles |
| GET | `/members/invitations` | List the last 100 invitations (`ADMIN`) |
| POST | `/members/invitations` | Issue `{roles?, expires_in_hours?}`; returns the code once (`ADMIN`) |
| POST | `/members/invitations/{id}/revoke` | Revoke an unused invitation (`ADMIN`) |
| POST | `/members/{id}/recovery` | Issue `{expires_in_minutes?, reset_mfa?}`; returns the code once (`ADMIN` + MFA) |
| GET | `/wallets` | Own wallet, or `?member_username=` for privileged roles |
| GET | `/wallets/{id}/transactions` | Wallet statement, `limit` and `offset` |
| GET | `/transactions/{id}` | Transaction and entries (parties/privileged) |
| POST | `/transfers` | Member-to-member DC transfer |

Invitation roles use the same assignable set as member creation: `MEMBER`,
`MARKET_ADMIN`, `BOUNTY_REVIEWER`, and `AUDITOR`. Issuing a code with any
non-member role requires a session MFA proof. Listing never returns the code.

The wallet list returns the caller's `MEMBER` wallet as a one-item list. The
legacy `total` and `total_balance` fields both carry the wallet balance.

### Monetary governance

| Method | Path | Description |
|---|---|---|
| GET | `/governance/proposals` | List proposals (`status`, `limit`, `offset`) |
| GET | `/governance/proposals/{id}` | Proposal, votes, tally, thresholds |
| POST | `/governance/proposals` | Create proposal (`DMC_MEMBER` + session MFA) |
| POST | `/governance/proposals/{id}/votes` | Vote (`DMC_MEMBER` + session MFA) |
| POST | `/governance/proposals/{id}/cancel` | Cancel an open proposal (proposer/`ADMIN`) |
| GET | `/governance/thresholds` | Current settings and DMC composition |

Proposal kinds: `ISSUANCE`, `ISSUANCE_ENVELOPE`, `RETIREMENT`,
`ASSET_ACQUISITION`. Categories: `GENESIS`, `EDUCATIONAL_REWARD`,
`PROJECT_CONTRIBUTION`, `ASSET_ACQUISITION`, `MONETARY_POLICY`, `RETIREMENT`,
`EXTRAORDINARY`.

`POST /governance/proposals` accepts optional `voting_starts_at`,
`voting_ends_at`, and `effective_at` ISO 8601 timestamps. The default voting
window starts now and ends in seven days; the default effective time is
immediate. A future start is a notice period. Votes before the start return
`VOTING_NOT_OPEN`; votes after the end return `VOTING_CLOSED`. Issuance and
retirement approved before a future effective time become `SCHEDULED` and are
executed by the governance worker when it arrives. A proposal whose window ends
without approval becomes `REJECTED` with a recorded note. A scheduled proposal
may still be cancelled.

Kind/category validation applies:

- `ASSET_ACQUISITION` must use the `ASSET_ACQUISITION` category.
- `GENESIS` must use the `ISSUANCE` kind.
- `RETIREMENT` must use `RETIREMENT` or `EXTRAORDINARY`.
- A second `GENESIS` proposal is rejected once one is open, approved, or
  executed.
- `recipient_username` is required for `ISSUANCE` and `ASSET_ACQUISITION`, and
  must not be supplied for other kinds.

Approving an `ASSET_ACQUISITION` moves it to `APPROVED`; no DC is issued at
approval. Issuance happens only through `POST /assets/acquisitions` after the
proposal is approved and its amount matches the computed offer. When a vote
reaches quorum and the configured threshold, other executable proposal kinds
are settled in the same database transaction as the vote.

A voter whose member wallet is the proposal recipient has a direct financial
interest and must vote `RECUSE`; any other vote returns
`403 CONFLICT_RECUSAL_REQUIRED`.

`MONETARY_POLICY` and `EXTRAORDINARY` proposals require two active evaluator
seats and at least two evaluator approvals. An eligible proposal does not
execute on DMC approval alone; it waits for the second evaluator approval.

### Educational rewards

| Method | Path | Description |
|---|---|---|
| GET | `/bounties` | List bounties (`status`, `limit`, `offset`) |
| GET | `/bounties/{id}` | Bounty, reviewer, team, milestones, submissions visible to caller |
| POST | `/bounties` | Create bounty (`BOUNTY_REVIEWER`/`ADMIN`) |
| POST | `/bounties/{id}/claim` | Claim an open bounty; the claimant becomes team leader |
| GET | `/bounties/{id}/team` | Team roster, shares, seats, and viewer controls |
| POST | `/bounties/{id}/team/join` | Request to join the team (`PENDING`) |
| POST | `/bounties/{id}/team/approve` | Approve `{member_id}` (leader/`ADMIN`) |
| POST | `/bounties/{id}/team/reject` | Reject `{member_id}` (leader/`ADMIN`) |
| POST | `/bounties/{id}/team/shares` | Set exact member shares in basis points (leader/`ADMIN`) |
| POST | `/bounties/{id}/team/consent` | Accept the current allocation as an active member |
| POST | `/bounties/{id}/team/leave` | Leave the team as an active member |
| POST | `/bounties/{id}/submissions` | Submit work (claimant or active team member) |
| POST | `/submissions/{id}/reviews` | Review/accept/reject; accepted work grants DC |
| GET | `/defences` | Own defences, or the reviewer queue |
| POST | `/bounties/submissions/{id}/defence` | Schedule a defence within five days |
| POST | `/defences/{id}/questions` | Add a reviewer question |
| POST | `/defences/{id}/responses` | Participant answers a question |
| POST | `/defences/{id}/complete` | Record `{understanding_score,outcome_note}` |
| POST | `/defences/{id}/decline` | Participant declines the defence |
| GET | `/bounties/submissions/{id}/verification` | Read the structured verification record |
| PUT | `/bounties/submissions/{id}/verification` | Save manual tests, checklist, report evidence, source inspection, benchmarks, reproducibility, and isolated-execution status |
| GET | `/rewards` | Reward grants visible to caller (`limit`, `offset`) |

A bounty reviewer cannot claim their own bounty. The claimant becomes the team
leader with 10000 basis points; `max_team_size` (1-8) bounds the seats. When a
member is approved the team rebalances to equal shares, with any remainder
assigned to the earliest joiners. Leaders may set exact shares totalling 10000
basis points; members whose share changed must accept the allocation again.
Joining members accept by being approved. A team payment requires every active
member to have accepted the allocation and rejects with
`409 ALLOCATION_NOT_ACCEPTED` otherwise. `GET /bounties/{id}/team` returns
`members`, `allocation_accepted`, `can_manage`, and `viewer_*` flags. Bounties
created before teams existed have no rows and fall back to the claimant
receiving 10000 basis points.

`POST /bounties` accepts optional `max_team_size` (default 1),
`registration_deadline` (ISO-8601, must be in the future), and `milestones`.
Each milestone carries `ordinal` (1-20, unique), `title`, optional
`deliverables`, `acceptance_criteria`, `deadline`, and a positive
`amount_minor`. Milestones are limited to 20 and their total may not exceed
`reward_max`. Published bounties lock their reward.

`POST /bounties/{id}/submissions` accepts an optional `milestone_id` belonging
to the bounty and still open for submission. Accepting a milestone submission
pays exactly that milestone amount, splits it across active team members by
`floor(amount * share_bps / 10000)`, marks the milestone `ACCEPTED`, and returns
the bounty to `CLAIMED` for further work. Accepting a submission without a
milestone is final: it pays the reviewed `reward_amount`, rejects with
`422 REWARD_EXCEEDS_MAX` when accepted milestones plus the final amount exceed
`reward_max`, and marks the bounty `ACCEPTED`. Envelope consumption, reward
grants, XP (3 per awarded DC), verified experience, the first-contribution
achievement, and the weekly entitlement are calculated per member from that
member's own share. One grant per submission and member is allowed; duplicate
payment returns `409 DUPLICATE_REWARD`. Accepted milestones remain settled if a
bounty is later cancelled.

Review bodies accept an optional `scores` object (`{"criterion": score}`) or
array (`[{"name": "criterion", "score": 90}]`). Scores are integers from 0 to
100 and must match the bounty rubric criteria. When scores are supplied,
`total_score` is computed from the rubric weights and stored with the criterion
scores; otherwise `total_score` remains required. An accepted review still
requires an approved reward envelope with sufficient remaining balance.

### Markets

| Method | Path | Description |
|---|---|---|
| GET | `/markets` | Market list and last/best prices |
| GET | `/markets/{id}/book` | Aggregated bids and asks |
| GET | `/markets/{id}/trades` | Recent executions (`limit`) |
| GET | `/markets/{id}/holdings` | Caller's commodity holdings |
| GET | `/orders` | Caller's orders |
| POST | `/orders` | Place a limit order; may fill immediately |
| DELETE | `/orders/{id}` | Cancel and refund the unfilled remainder |
| POST | `/markets/{id}/treasury-orders` | Treasury sell order (`DMC_MEMBER` + session MFA) |
| POST | `/markets/{id}/allocations` | Allocate club stock (`DMC_MEMBER` + session MFA) |
| GET | `/trades/{id}` | Trade detail (parties/privileged) |

Orders have `side` `BUY` or `SELL`, a positive integer `price` in DC minor
units per unit, and a positive integer `quantity`. Only limit orders are
supported. Trades execute at the resting order's price with price-time
priority. A member never trades with their own resting order.

Buy orders escrow DC immediately. Sell orders reserve commodity holdings
immediately. Cancellations refund only the unfilled remainder.

Treasury sell prices must meet the market's recorded USD reference converted
to DC using the latest verified DCPI or opening reference, rounded up.
Allocation targets must be different active members; allocating treasury
holdings to oneself is forbidden.

### Assets and auctions

| Method | Path | Description |
|---|---|---|
| GET | `/assets` | Asset register (`status`, `category`, `limit`, `offset`) |
| GET | `/assets/{id}` | Asset detail; privileged roles also see valuations/acquisitions |
| POST | `/assets` | Register club-owned asset (`ADMIN`/`DMC_MEMBER`) |
| POST | `/assets/{id}/valuations` | Record valuation evidence (`DMC_MEMBER`/`EVALUATOR`) |
| GET/POST | `/assets/{id}/events` | Asset lifecycle history or a new inspection/custody/condition event |
| GET | `/assets/disposals` | Disposal proposal queue |
| POST | `/assets/{id}/disposals` | Propose disposal with a reason |
| POST | `/assets/disposals/{id}/decide` | Approve or reject disposal (`ADMIN` + MFA, not the proposer) |
| POST | `/assets/acquisitions` | Proposal-backed acquisition and issuance (`DMC_MEMBER` + session MFA) |
| GET | `/inventory` | Inventory aggregates |
| GET | `/auctions` | Auction list (`status`, `limit`, `offset`) |
| GET | `/auctions/{id}` | Auction, asset, bids |
| POST | `/auctions` | Open auction (`DMC_MEMBER` + session MFA) |
| POST | `/auctions/{id}/bids` | Bid; escrows the bid amount |
| POST | `/auctions/{id}/close` | Close after the deadline (`DMC_MEMBER`/`MARKET_ADMIN` + MFA) |
| POST | `/auctions/{id}/confirm` | Winner confirms receipt; releases escrow |
| POST | `/auctions/{id}/dispute` | Winner opens a dispute |
| POST | `/auctions/{id}/resolve-dispute` | Resolve a dispute (`ADMIN`/`DMC_MEMBER` + MFA) |

`POST /assets/acquisitions` requires:

```json
{
  "proposal_id": "approved ASSET_ACQUISITION proposal UUID",
  "seller_username": "alice",
  "asset": {
    "name": "Used USB-C dock",
    "description": "Club acquisition from a member offer",
    "category": "Computer peripherals",
    "condition_grade": "USED_GOOD",
    "quantity": 1
  },
  "usd_value_cents": 5000,
  "haircut_bps": 1000,
  "evidence": "Member offer and condition photographs",
  "procurement": false
}
```

The proposal must be `APPROVED`, its category must be `ASSET_ACQUISITION`, its
recipient must be the seller, and its amount must exactly equal the computed DC
offer. A proposal can back only one acquisition, and the DMC member cannot
acquire their own asset. Callers cannot supply a reference price; the server
uses a non-stale index snapshot or the opening reference.

Acquisition calculation:

```
DC minor units = usd_cents * (10000 - haircut_bps) * 100
                 / (10000 * reference_usd_cents_per_dc)
```

The division is integer truncation. Procurement spending cannot exceed the
configured USD budget.

Auction reserves must be at least the asset's recorded liquidation value
expressed in DC using the latest verified DCPI or opening reference, rounded
up. The seller and the auction creator cannot bid. The buyer, seller, and
auction creator cannot resolve the auction's dispute.

### Index and reports

| Method | Path | Description |
|---|---|---|
| GET | `/index` | Latest indicative purchasing-power snapshot |
| GET | `/index/history` | Snapshot history (`limit`, default 30) |
| GET | `/index/baskets` | Basket versions |
| POST | `/index/baskets` | Create basket version (`DMC_MEMBER` + session MFA) |
| POST | `/index/snapshots` | Compute and persist a snapshot (`DMC_MEMBER` + MFA, or `EVALUATOR`) |
| GET | `/reports/supply` | Supply, retirement and reconciliation (`ADMIN`/`DMC`/`EVALUATOR`/`AUDITOR`) |
| GET | `/reports/analytics` | Velocity, concentration, market, inventory |
| GET | `/reports/audit` | Audit events and chain verification (`limit`, `offset`) |
| GET | `/audit/verify` | Verify the audit hash chain (`limit`) |
| GET | `/public/stats` | Public aggregate statistics |
| GET | `/health` | Liveness and database connectivity |

The index is an indicative reference derived from settled transactions and
documented USD valuations. It is not money, a security, a cash conversion rate,
a redemption promise, or a claim of guaranteed purchasing power. When the
configured minimum observations are not met, the previous verified value is
preserved, marked stale, and the observation counts are reported. Only settled
trades with positive price and quantity are used; the pilot excludes MAD
outliers and does not apply a member-dominance filter.

`GET /reports/supply` returns `reconciliation.entries_balanced` as a boolean and
`reconciliation.unbalanced_transactions` as the count. `GET /complaints`
includes a `total`.

### Privacy

| Method | Path | Description |
|---|---|---|
| GET | `/privacy/export` | Export own profile, wallets, ledger entries, orders, submissions, rewards, votes, and complaints |
| POST | `/privacy/deletion-request` | Record an account-deletion request (`reason`); returns `202` |

An export is sent as a JSON attachment named `dcms-export.json`. It normalises
timestamps and booleans, and includes the caller's orders. The current exporter
serialises order `price` and `remaining` as text; `quantity` is numeric.

A deletion request is recorded as an `ACCOUNT_DELETION_REQUEST` complaint for
review; it does not immediately destroy financial or audit records that may be
retained for legal or audit purposes.

### Administration

| Method | Path | Description |
|---|---|---|
| GET | `/disclosures` | Public disclosure list |
| POST | `/disclosures` | Publish a versioned disclosure (`ADMIN`) |
| POST | `/complaints` | File a complaint |
| GET | `/complaints` | Complaint register (`ADMIN`/`EVALUATOR`/`AUDITOR`) |
| POST | `/complaints/{id}/resolve` | Resolve a complaint (`ADMIN`) |
| POST | `/members/{id}/suspend` | Suspend a member and revoke sessions (`ADMIN`) |
| POST | `/members/{id}/reactivate` | Reactivate a member (`ADMIN`) |
| POST | `/members/{id}/revoke-sessions` | Revoke a member's sessions (`ADMIN`) |
| POST | `/members/{id}/anonymize` | Anonymize with `{confirmation:"ANONYMIZE"}` (`ADMIN`) |
| GET | `/features` | Public map of enabled modules and the maintenance state |
| GET | `/admin/features` | Full feature catalogue with live state (`ADMIN`/`AUDITOR`) |
| PUT | `/admin/features/{code}` | `{enabled, reason}`; requires `ADMIN` and a verified second factor |
| GET | `/admin/overview` | Engine, database size, counts, integrity, recent audit (`ADMIN`/`AUDITOR`) |
| GET | `/admin/audit` | Audit events, paginated (`ADMIN`/`AUDITOR`) |
| GET | `/admin/settings` | Organization thresholds, index window, budget, XP rate (`ADMIN`/`AUDITOR`) |
| PUT | `/admin/settings` | Update settings; requires `ADMIN` and a verified second factor |
| GET | `/admin/members` | Search/filter/paginate members with roles (`ADMIN`/`AUDITOR`) |
| PUT | `/admin/members/{id}/roles` | Replace roles with `{roles:[...]}`; requires `ADMIN` and a verified second factor |

Module flags are enforced before routing. A disabled module returns
`403 FEATURE_DISABLED` from every handler; `maintenance_mode` returns
`503 SERVICE_UNAVAILABLE` for non-administrative API traffic. Every change is
written to the audit chain with the actor, reason, and before/after state.

Administrators cannot suspend, reactivate, revoke sessions for, or anonymize
their own account through these routes. System members cannot be changed here.

### XP

| Method | Path | Description |
|---|---|---|
| GET | `/xp` | Earned XP, deterministic-use XP, verified experience, level, rate, fragments, vouchers |
| GET | `/xp/history` | Append-only XP provenance, `limit` and `offset` |
| GET | `/xp/conversion/quote?dc_amount=` | Current rate and resulting deterministic-use XP |
| POST | `/xp/conversions` | `{dc_amount,rate_milli}`; requires `Idempotency-Key` |
| POST | `/xp/rate/adjust` | Recalculate the managed rate (`DMC_MEMBER`/`ADMIN`, MFA) |

`dc_amount` is whole DC in minor units (100 per DC). Conversion is one way:
DC moves to the Treasury and deterministic-use XP is issued. A stale
`rate_milli` returns `409 RATE_CHANGED` without charging anything.

### Archive

| Method | Path | Description |
|---|---|---|
| GET | `/archive/overview` | XP summary, collection progress, pity counters, recent cards |
| GET | `/archive/collections` | Collection definitions with owned/total counts |
| GET | `/archive/cards` | Catalog filters: `collection`, `rarity`, `search`, `ownership`, `scope` |
| GET | `/archive/cards/{id}` | Definition, owned instances, and active market listings |
| GET | `/archive/binder` | Owned instances |
| POST | `/archive/pulls` | `{batch_size:1|5|10}`; requires `Idempotency-Key` |
| POST | `/archive/cards/{id}/purchase` | Direct purchase; requires `Idempotency-Key` |
| POST | `/archive/instances/{id}/dismantle` | Convert a duplicate into fragments; requires `Idempotency-Key` |
| POST | `/archive/craft` | `{card_definition_id}`; fragments and XP; requires `Idempotency-Key` |
| GET | `/archive/vouchers` | Selection vouchers |
| POST | `/archive/vouchers/{id}/redeem` | `{card_definition_id}`; requires `Idempotency-Key` |
| POST | `/archive/instances/{id}/customize` | `{treatment,inscription?}`; requires `Idempotency-Key` |
| POST | `/archive/wishlist` | `{card_definition_id,wanted}` |
| GET | `/archive/scratch` | Weekly scratch entitlements and committed outcomes |
| POST | `/archive/scratch/{id}/reveal` | Reveal once; repeats return the recorded outcome |
| GET | `/archive/achievements` | Achievement definitions and award state |
| POST | `/archive/achievements/{code}/grant` | Manual award (`ARCHIVE_ADMIN`/`ADMIN`) |

Pulls consume earned XP only. The server uses a cryptographically secure
generator, enforces published rarity weights and pity counters, and returns the
original committed result for an idempotent replay. Catalog prices, fragment
yields, crafting costs, and customization costs follow the governing schedule.

### Card market

| Method | Path | Description |
|---|---|---|
| GET | `/card-market/listings` | Active fixed-price listings |
| GET | `/card-market/listings/mine` | Own listings |
| POST | `/card-market/listings` | `{instance_id,price_xp}`; requires `Idempotency-Key` |
| POST | `/card-market/listings/{id}/cancel` | Cancel an active listing |
| POST | `/card-market/listings/{id}/buy` | Settle in XP; requires `Idempotency-Key` |
| GET | `/card-market/offers` | Received and sent offers |
| POST | `/card-market/offers` | `{instance_id,price_xp}`; requires `Idempotency-Key` |
| POST | `/card-market/offers/{id}/respond` | `{action:accept|reject|counter,counter_price_xp?}` |
| GET | `/card-market/swaps` | Swap proposals involving the caller |
| POST | `/card-market/swaps` | `{offered_instance_id,requested_instance_id}` |
| POST | `/card-market/swaps/{id}/respond` | `{action:accept|reject}` |
| GET | `/card-market/sales` | Completed sales visible to the caller |

The seller receives deterministic-use XP equal to the price minus a fee of
`ceil(0.05 * price)`. Achievement cards, creator editions, and restricted
credentials cannot be listed, offered, swapped, customized, or dismantled where
the edition rules prohibit it.

### Notifications

| Method | Path | Description |
|---|---|---|
| GET | `/notifications` | Own notifications; `?unread=1` for unread only |
| POST | `/notifications/{id}/read` | Mark one notification read |
| POST | `/notifications/read-all` | Mark all unread notifications read |

Notifications are written inside the same transaction as the event that caused
them. They are informational and never a prerequisite for a financial
operation.

### Evidence

| Method | Path | Description |
|---|---|---|
| POST | `/evidence/uploads` | Declare a chunked upload with metadata and association |
| PUT | `/evidence/uploads/{id}/chunks` | Send a chunk; index in `X-DCMS-Chunk-Index` |
| POST | `/evidence/uploads/{id}/complete` | Assemble, hash, store, and create the record |
| DELETE | `/evidence/uploads/{id}` | Cancel an in-progress upload |
| GET | `/evidence` | List visible records; filter by `association_type` and `association_id` |
| GET | `/evidence/{id}/download` | Authorized file download; `?inline=1` for approved images |
| POST | `/evidence/{id}/review` | Admin or auditor decision with a reason where required |
| POST | `/evidence/{id}/retention` | Set a hold or retention date (`ADMIN`) |

Uploads are limited to 20 MB per file by default, 500 MB per member, and 5 GB
per organization. Content is stored outside PostgreSQL, addressed by SHA-256,
and starts `QUARANTINED` with `scan_status = NOT_SCANNED`. Configure
`DCMS_EVIDENCE_SCANNER` or run `dcms-server --scan-evidence <command>` to record
`PASSED` or `FAILED`; without a scanner the file remains `NOT_SCANNED`.
`dcms-server --collect-evidence-garbage` expires partial uploads and purges
tombstoned objects after retention. A private record is visible to its uploader,
administrators, auditors, and attached reviewers. Verification is an explicit
audited decision; it is not inferred from an upload. See [EVIDENCE.md](EVIDENCE.md).

### Treasury and shop

| Method | Path | Description |
|---|---|---|
| GET | `/treasury/budget` | Category budgets, committed, spent, and remaining |
| GET/POST | `/treasury/suppliers` | Supplier records (`ADMIN`/`MARKET_ADMIN`) |
| GET/POST | `/treasury/procurement` | Procurement proposals |
| GET | `/treasury/procurement/{id}` | Proposal detail |
| POST | `/treasury/procurement/{id}/approve` | Budget-checked approval (`ADMIN`/`MARKET_ADMIN` + MFA) |
| POST | `/treasury/procurement/{id}/order` | Mark ordered (+ MFA) |
| POST | `/treasury/procurement/{id}/receive` | Record actual cost, receipt, and inventory (+ MFA) |
| POST | `/treasury/procurement/{id}/cancel` | Cancel with a reason |
| GET/POST | `/treasury/requests` | Member demand and its records |
| POST | `/treasury/requests/{id}/decide` | Accept, decline, or mark purchased |
| GET/POST | `/shop/items` | Browse, or list an in-inventory asset |
| POST | `/shop/items/{id}/withdraw` | Withdraw an unreserved listing |
| GET | `/shop/orders` | Own orders, or all orders for treasury |
| POST | `/shop/items/{id}/orders` | Reserve stock and pay DC; requires `Idempotency-Key` |
| POST | `/shop/orders/{id}/confirm` | Confirm delivery and release inventory |
| POST | `/shop/orders/{id}/cancel` | Cancel and refund DC |
| POST | `/shop/orders/{id}/dispute` | Open a buyer dispute |
| POST | `/shop/orders/{id}/resolve` | Treasury refund or complete a dispute |

The USD procurement budget is separate from DC monetary authorization. Shop
purchases move DC from the buyer to the treasury wallet; refunds move it back.
See [TREASURY.md](TREASURY.md).

### Sanctions

| Method | Path | Description |
|---|---|---|
| GET | `/sanctions` | Own sanctions, or all sanctions for reviewers |
| POST | `/sanctions` | Propose `{member_id,kind,reason,evidence?,duration_minutes?}` |
| POST | `/sanctions/{id}/approve` | Activate with MFA (`ADMIN`); optional `penalty_minor` |
| POST | `/sanctions/{id}/reject` | Reject a proposal with a note |
| POST | `/sanctions/{id}/appeal` | Subject appeals an active sanction |
| POST | `/sanctions/{id}/appeal-decide` | `{decision,note}` as an independent reviewer |

Kinds are `WARNING`, `RESTRICTION`, and `SUSPENSION`. A suspension sets the
member status to `SUSPENDED` and revokes sessions; expiry restores `ACTIVE` when
no other suspension remains. See [SANCTIONS.md](SANCTIONS.md).

### Deadline suspensions

| Method | Path | Description |
|---|---|---|
| GET | `/deadlines/suspensions` | Announced organization, project, and individual extensions |
| POST | `/deadlines/suspensions` | Record an extension (`ADMIN` + MFA) |

The original deadline, revised deadline, reason, affected member or obligation,
authorizer, and announcement time are recorded. See
[GOVERNANCE.md](governance/GOVERNANCE.md).

### Printing

| Method | Path | Description |
|---|---|---|
| GET/POST | `/print/editions` | Active editions, or create a draft (`ADMIN`/`MARKET_ADMIN`) |
| POST | `/print/editions/{id}/status` | Activate with MFA and an authorization reference, pause, or retire |
| GET | `/print/orders` | Own orders, or all orders for treasury |
| POST | `/print/editions/{id}/orders` | Submit and pay DC; requires `Idempotency-Key` |
| POST | `/print/orders/{id}/approve` | Treasury approval with MFA |
| POST | `/print/orders/{id}/batch` | Start a production batch |
| POST | `/print/orders/{id}/ready` | Mark ready for delivery |
| POST | `/print/orders/{id}/shipment` | Record carrier, tracking number, and external reference |
| GET | `/print/batches/{batch}/export` | Download a production-batch CSV |
| POST | `/print/orders/{id}/deliver` | Record delivery |
| POST | `/print/orders/{id}/cancel` | Cancel and refund |
| POST | `/print/orders/{id}/reprint` | Buyer defect report |
| POST | `/print/orders/{id}/resolve` | Treasury reprint or refund |

Print designs must use 63 x 88 mm trim, 3 mm bleed, portrait, and at least
300 DPI. The batch export is the vendor handoff; carrier and tracking fields are
recorded per order. See [PRINTING.md](PRINTING.md).

### Content proposals

| Method | Path | Description |
|---|---|---|
| GET | `/content/proposals` | Own proposals, or the review queue |
| POST | `/content/proposals` | `{kind,title,description,license?,attribution?}` |
| POST | `/content/proposals/{id}/review` | Accept or reject; acceptance opens a `MEMBER_CONTENT` bounty |

Kinds are `CARD_ART`, `ARTWORK`, `EDUCATIONAL_ENTRY`, `CAMPAIGN_CHAPTER`,
`GAME_SCENARIO`, `MECHANIC`, `COSMETIC`, `CHALLENGE`, and `BALANCE_CHANGE`.
Acceptance requires `reward_min`, optional `reward_max`, and an optional
`difficulty`/`deadline`; the accepted proposal is linked to the new bounty.

### Service marketplace

| Method | Path | Description |
|---|---|---|
| GET/POST | `/services/listings` | Browse or publish a service listing |
| POST | `/services/listings/{id}/cancel` | Cancel an open listing you own |
| POST | `/services/listings/{id}/orders` | Order and hold DC in escrow |
| GET | `/services/orders` | Own orders, or all for reviewers |
| POST | `/services/orders/{id}/deliver` | Provider marks delivery |
| POST | `/services/orders/{id}/complete` | Buyer releases escrow |
| POST | `/services/orders/{id}/dispute` | Open a dispute with a reason |
| POST | `/services/orders/{id}/resolve` | Reviewer releases or refunds escrow |

Listings require a title, scope, deliverable, completion conditions, positive
price, and a policy attestation. Self-ordering and resolution by a party are
rejected. See [SERVICES.md](SERVICES.md).

### Atlas

| Method | Path | Description |
|---|---|---|
| GET | `/atlas` | Regions, chapters, prerequisites, and own progress |
| POST | `/atlas/chapters/{code}/complete` | Record a verified chapter completion |
| GET | `/atlas/challenges` | Challenge definitions and own latest submission |
| POST | `/atlas/challenges/{code}/submissions` | Submit `{content}` as challenge evidence |
| GET | `/atlas/submissions` | Own submissions; reviewers see the organization queue |
| POST | `/atlas/submissions/{id}/review` | Record `{decision,score,feedback}` as a reviewer |
| GET | `/atlas/admin` | Draft and published catalogue (`ADMIN`) |
| POST | `/atlas/admin/regions` | Save `{code,name,description?,season_code?,starts_at?,ends_at?}` |
| POST | `/atlas/admin/challenges` | Save a challenge draft |
| POST | `/atlas/admin/chapters` | Save a chapter draft |
| POST | `/atlas/admin/regions/{code}/publish` | Publish a region |
| POST | `/atlas/admin/challenges/{code}/publish` | Publish a challenge |
| POST | `/atlas/admin/chapters/{code}/publish` | Publish a chapter |

Chapter completion checks the prerequisite, the linked completed Build Lab
scenario (not a sandbox), or the linked accepted challenge in the same
transaction. Each chapter pays XP once. A member cannot review their own
challenge, and only one submission per member and challenge can be accepted.
Region start and end windows control visibility: future seasons stay hidden,
ended seasons remain readable with `ended` set and archived chapters, and a
chapter outside its active window cannot award progress.

### Community objectives

| Method | Path | Description |
|---|---|---|
| GET | `/community/objectives` | Goals with live progress and own share |
| POST | `/community/objectives` | Create a goal (`ADMIN` + MFA) |
| POST | `/community/objectives/{id}/settle` | Check and settle a goal (`ADMIN` + MFA) |
| POST | `/community/objectives/{id}/cancel` | Cancel an active goal (`ADMIN` + MFA) |

Sources are `BOUNTY_ACCEPTED`, `ATLAS_CHALLENGE`, and
`BUILD_LAB_COMPLETED`; the optional `source_filter` narrows by bounty category,
challenge kind, or session mode. Each distinct contributor receives the stated
100-400 XP once. See [COMMUNITY.md](COMMUNITY.md).

### Profiles and mastery

| Method | Path | Description |
|---|---|---|
| GET | `/profiles/me` | Own editable profile, privacy settings, and mastery |
| PUT | `/profiles/me` | Update supplied fields; omitted fields stay unchanged |
| GET | `/profiles/member/{username}` | Published profile, or a private marker |
| GET | `/profiles/leaderboard` | Opted-in verified-contribution leaderboard |
| POST | `/profiles/mastery` | Award a stage `{member_id,track_code,stage,evidence}` (`ADMIN` + MFA) |

Profiles are private by default. `profile_visibility` is `PRIVATE` or
`MEMBERS`; contribution, collection, and achievement sections have separate
consent flags. Profile pictures must be verified, organization-visible image
evidence uploaded by the member. See [PROFILES.md](PROFILES.md).

### Abuse review

| Method | Path | Description |
|---|---|---|
| GET | `/abuse/flags` | Review queue (`ADMIN`, `EVALUATOR`, `AUDITOR`) |
| POST | `/abuse/scan` | Run detectors now (`ADMIN` + MFA) |
| POST | `/abuse/flags/{id}/review` | `{status:REVIEWED|DISMISSED,note}` |

Flags are review leads: duplicate evidence hashes, circular member transfers
inside 24 hours, rapid card resales, and circular card trades between the same
pair inside 24 hours. A flag never establishes guilt. The worker repeats the
scan and the unique key prevents duplicate flags.

### Build Lab

| Method | Path | Description |
|---|---|---|
| GET | `/build-lab/cards` | Functional card library, costs, and descriptions |
| GET | `/build-lab/scenarios` | Published scenarios |
| GET | `/build-lab/scenarios/{code}` | Scenario rules, components, objectives, hidden counts |
| GET | `/build-lab/decks` | Own saved decks |
| POST | `/build-lab/decks` | `{name,cards}`; exactly twelve unique cards |
| GET | `/build-lab/sessions` | Sessions the caller has joined |
| POST | `/build-lab/sessions` | `{scenario_code,mode,deck_id?}`; requires `Idempotency-Key` |
| GET | `/build-lab/sessions/{id}` | Authorized public session state |
| POST | `/build-lab/sessions/{id}/join` | Join a lobby |
| POST | `/build-lab/sessions/{id}/start` | Host starts a lobby |
| POST | `/build-lab/sessions/{id}/actions` | `{card_code,target_id?}`; requires `Idempotency-Key` |
| POST | `/build-lab/sessions/{id}/end-turn` | End the current player's turn; requires `Idempotency-Key` |
| POST | `/build-lab/sessions/{id}/abandon` | Host abandons the session |
| GET | `/build-lab/sessions/{id}/replay` | Ordered action log, latest checkpoint, and post-checkpoint actions |
| GET | `/build-lab/sessions/{id}/checkpoints` | Snapshot list, authorized participants or auditors |
| GET | `/build-lab/admin/scenarios` | Draft and published catalogue (`ADMIN`) |
| POST | `/build-lab/admin/scenarios` | Validate and save a draft (`ADMIN`) |
| PUT | `/build-lab/admin/scenarios/{code}` | Save a new version and unpublish (`ADMIN`) |
| POST | `/build-lab/admin/scenarios/{code}/publish` | Publish the current version (`ADMIN`) |

The server stores the authoritative state, validates each card, and strips
hidden defect details from ordinary responses. Card and end-turn replays with
the same idempotency key return the existing session state without applying the
action twice. Replay responses include the latest compact checkpoint and the
actions after it, so a long session can be reconstructed without replaying
every action from the beginning.

### AI subsidy

| Method | Path | Description |
|---|---|---|
| GET | `/ai/models` | Model pricing registry |
| POST | `/ai/models` | Register a priced model (`ADMIN`/`DMC_MEMBER`) |
| GET | `/ai/eligibility` | Accepted rewarded submissions, models, envelopes, reviewer flag |
| GET | `/ai/claims` | Own claims, or all claims for reviewers |
| GET | `/ai/claims/{id}` | Claim detail and current calculation |
| POST | `/ai/claims` | Submit a claim; requires `Idempotency-Key` |
| POST | `/ai/claims/{id}/review` | Approve or reject (`BOUNTY_REVIEWER`/`ADMIN`/`EVALUATOR`) |
| POST | `/ai/claims/{id}/cancel` | Cancel a pending claim |
| GET | `/ai/appeals` | Own appeals, or all appeals for reviewers |
| POST | `/ai/claims/{id}/appeals` | Open an appeal with `{reason,evidence?}` |
| POST | `/ai/appeals/{id}/decide` | `{decision,note,adjustment_minor?,envelope_id?}` |

Approval requires a decision note and an approved issuance envelope. The
settlement records one issuance transaction, one AI subsidy XP event, and the
envelope consumption in the same database transaction.

## Security invariants

- **Session-bound MFA:** MFA verification belongs to the current session. A
  member with MFA enabled must complete TOTP at login, or confirm enrollment on
  the current session, before DMC actions that require an MFA proof.
- **Proposal-backed acquisition:** `POST /assets/acquisitions` executes only an
  approved `ASSET_ACQUISITION` proposal whose amount matches the computed offer
  and whose recipient is the seller. Approval itself does not issue DC.
- **Separation of duties:** bounty reviewers cannot claim their own bounties;
  auction sellers and creators cannot bid, and conflicted parties cannot
  resolve disputes; allocations and acquisitions cannot target the acting DMC
  member; governance voters with a direct recipient interest must RECUSE.
- **Idempotency:** transfers, order placement, acquisitions, auction creation
  and bids, treasury orders, and allocations require `Idempotency-Key`.
- **Audit integrity:** `GET /reports/audit` returns audit events plus chain
  verification, and `GET /audit/verify` checks hash linkage from genesis through
  the requested window, reporting `chain_complete` and the first invalid
  sequence if any.
- **Security headers:** static and API responses receive CSP, frame, content-
  type, referrer, cache, and HSTS headers where configured.
- **Production cookies:** production startup requires
  `DCMS_COOKIE_SECURE=true`; TLS must terminate in front of the server so the
  session cookie is sent with `Secure`.

## Data visibility

- Public: aggregate statistics, the indicative index, disclosures, and health.
- Members: own balances, own transactions, own orders, own submissions, market
  data.
- Trading parties: their own trades and escrow states.
- Marketplace administrators: marketplace operations.
- DMC, evaluators, and auditors: monetary and audit visibility; evaluators can
  also record asset valuations and index snapshots.
- Auditors: read-only financial and governance history.
- No response exposes password hashes, MFA secrets, session tokens or another
  organisation's data.

## OpenAPI

The complete OpenAPI 3.1 description is
[`docs/api/openapi.yaml`](api/openapi.yaml). Every path in this document is
present there with its security requirements and response schemas.
