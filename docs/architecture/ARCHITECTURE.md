# Architecture

This document describes the intended architecture of DCMS. It separates what
is present in the source tree from what is design only.

Status legend:

- **Present**: visible in the repository at the time of writing.
- **Partial**: schema, type, or skeleton exists, but the end-to-end behavior
  does not.
- **Planned**: design only. Do not assume it works.

The repository is under active implementation. Check the source tree before
relying on any status statement.

## 1. Design goals

1. Correct money handling: integer minor units, balanced double-entry
   transactions, no negative member balances, no silent supply changes.
2. Governed issuance: only the DMC can authorize issuance or retirement, with
   recorded rationale, votes, and effective dates.
3. Auditability: append-only financial records and a per-organization hash
   chain that makes tampering detectable.
4. Small operational footprint: one native service and one PostgreSQL
   database, self-hostable on modest hardware.
5. Clear separation between live and simulated economies.
6. A security baseline aligned with OWASP ASVS 5.0 Level 2 as a target, not a
   certification.

## 2. Non-goals

- Distributed consensus, blockchain, or token issuance.
- Custody of external funds, cash deposits, or redemption.
- A DC/USD trading pair or any promise of convertibility.
- Microservice orchestration, message brokers, or multi-region active-active
  deployment in the first version.
- General-purpose banking, lending, interest, or securities features.
- Legal or regulatory certification.

## 3. System context

```
+-----------------------------+
| Browser                     |
| TypeScript 5.9.3 -> ES5     |
| Rollup IIFE, XHR, no SPA    |
+--------------+--------------+
               | HTTPS
               v
+-----------------------------+
| Reverse proxy               |
| TLS termination, headers    |
+--------------+--------------+
               | HTTP (loopback or private network)
               v
+-----------------------------+
| dcms-server                 |
| C++17, Drogon               |
| controllers                 |
| application services        |
| domain modules              |
| infrastructure adapters     |
+--------------+--------------+
               | SQL (parameterized)
               v
+-----------------------------+
| PostgreSQL                  |
| system of record            |
| constraints and triggers    |
+-----------------------------+

Side dependencies:
- libsodium for Argon2id password hashing.
- OpenSSL for TLS-related primitives and hashing support.
```

The frontend source and build output are present. The server serves
`frontend/public` when it exists. The HTTP API currently exposes only
`GET /api/v1/health`; the routes for authentication, ledger, governance, and
marketplace workflows are planned.

## 4. Layers

| Layer | Responsibility | Examples | Status |
|---|---|---|---|
| Presentation | HTTP routes, request parsing, response rendering, browser UI | Drogon routes and `HttpSupport`, TypeScript pages | Health route and static frontend present; most routes planned |
| Application | Use-case orchestration, authorization checks, transaction boundaries, idempotency | Auth context, ledger posting, future services | Auth and ledger pieces present; most use cases planned |
| Domain | Invariants and calculations independent of transport and storage | Money, ledger rules, voting, valuation, matching, index math | Present, unverified |
| Infrastructure | Persistence, cryptography, clock, identifiers, outbox delivery | Database, migrations, security, audit, configuration | Present, unverified |
| Database | Durable state, relational constraints, append-only enforcement | Migrations, triggers, indexes | Schema draft present |

Dependency rule: presentation depends on application; application depends on
domain and infrastructure interfaces; domain depends on neither. Controllers
must not issue SQL directly. Domain code must not depend on Drogon types.

## 5. Module map

| Module | Responsibility | Main tables | Status |
|---|---|---|---|
| Identity and sessions | Accounts, password hashes, roles, sessions, CSRF tokens | `members`, `roles`, `member_roles`, `sessions` | Schema, session lookup, and crypto helpers present; login and logout routes planned |
| Organizations | Tenant boundary, deployment profile, settings | `organizations`, `organization_settings` | Schema present; setup flows planned |
| Ledger | Wallets, transactions, entries, control accounts, escrow holds | `wallets`, `ledger_transactions`, `ledger_entries` | Schema, triggers, domain rules, and posting service present; routes planned |
| Governance | Proposals, votes, thresholds, execution, envelopes | `monetary_proposals`, `governance_votes` | Schema and vote evaluation present; proposal workflow and execution planned |
| Bounties | Listings, submissions, reviews, reward grants | `bounties`, `submissions`, `reviews`, `reward_grants` | Schema present; workflow planned |
| Assets | Inventory, valuations, acquisitions, movements | `assets`, `asset_valuations`, `asset_acquisitions`, `inventory_movements` | Schema and valuation helper present; workflow planned |
| Markets | Markets, holdings, orders, trades, escrow | `markets`, `market_holdings`, `orders`, `trades`, `escrows` | Schema and matching domain present; persistence and routes planned |
| Auctions | Asset auctions and bid escrow | `auctions`, `auction_bids`, `escrows` | Schema present; engine planned |
| Index and analytics | Basket versions, observations, snapshots, indicators | `index_baskets`, `index_basket_items`, `index_observations`, `index_snapshots` | Schema and index math present; ingestion and snapshots planned |
| Audit | Audit events, chain head, verification | `audit_events`, `audit_heads` | Schema, writer, and verifier present; head-anchoring gap and routes planned |
| Disclosures and disputes | Published disclosures, complaints, escrow disputes | `disclosures`, `complaints`, `dispute_cases` | Schema present; workflow planned |
| Reliability | Idempotency records, outbox events | `idempotency_keys`, `outbox_events` | Schema and idempotency helper present; outbox use planned |
| Simulation | Isolated classroom economies | Organization profile plus `simulated` flags | Schema and UI labels partial; flows planned |

## 6. Request flow

Intended flow for a state-changing request:

1. TLS terminates at a reverse proxy. The proxy forwards to the application on
   a private interface.
2. Drogon routes the request to a controller.
3. The controller reads the session cookie. Only a hash of the session token is
   stored in `sessions`; the raw token is not persisted.
4. The session is checked for expiry and status. Expired or revoked sessions
   are rejected.
5. For state-changing requests, the controller verifies the `x-csrf-token`
   header against the session record. The design does not rely on `SameSite`
   cookies because the IE11 baseline cannot support the full modern cookie
   model.
6. Authorization runs server-side: role check, organization scope, and resource
   ownership. Deny by default. Client-side hiding is never an authorization
   control.
7. Input is validated and normalized at the boundary. Money is parsed into
   minor units. Identifiers are checked for the expected type and organization.
8. The application service opens one database transaction, or joins the
   caller's transaction when the use case composes other services.
9. The service applies domain rules, writes ledger entries, updates state,
   appends an audit event, records an idempotency key when supplied, and writes
   an outbox event when asynchronous work is needed.
10. The transaction commits. Deferred constraints verify that each ledger
    transaction is balanced and that member balances are not negative.
11. The response is rendered without secrets or internal identifiers that the
    caller is not authorized to see. Errors are generic at the boundary and
    detailed only in server logs.

Read-only requests follow the same authentication, authorization, and
organization-scoping steps, without a write transaction.

## 7. Database authority

PostgreSQL is the system of record. There is no separate in-memory source of
truth for balances, orders, or governance state.

Migrations are applied by `dcms-server --migrate` or the helper script. The
runner records each file in `schema_migrations` and applies each migration in
its own transaction. Version 004 adds an opening purchasing-power reference
used only until a verified index snapshot exists.

Key rules enforced in the schema draft:

- Every organization-owned row carries `organization_id`.
- `wallets.balance` is a cache of ledger entries, updated by the
  `ledger_entries_apply` trigger after each entry insert.
- A `wallets_non_negative` trigger rejects negative balances except for the
  `ISSUANCE_CONTROL` and `RETIREMENT_CONTROL` wallets, which are contra
  accounts and are expected to carry negative or positive balances
  respectively.
- `ledger_entries` rejects updates and deletes through the
  `forbid_mutation` trigger. `ledger_transactions` rejects deletes.
- `ledger_transactions_balance` is a deferrable constraint trigger that
  requires at least two entries and a zero sum at commit.
- `audit_events` rejects updates and deletes.
- `orders` has a partial index for the open book by market, side, status,
  price, and creation time.
- `trades` enforces `buyer_id <> seller_id`.
- `idempotency_keys` is keyed by organization, member, scope, and key.

Application code must not bypass these constraints. Direct SQL fixes that
disable triggers or edit append-only tables are prohibited.

## 8. Transaction boundaries

The intended boundary is one command, one transaction.

Within a single transaction:

1. Authorization-relevant reads and writes.
2. Domain validation.
3. Ledger transaction plus entries.
4. Wallet balance updates through trigger.
5. Audit event append and chain head update.
6. Idempotency record, if the command accepts an idempotency key.
7. Outbox event, if downstream work is required.

Commit-time checks:

- The ledger transaction sums to zero and has at least two entries.
- No member, treasury, or escrow wallet is negative.
- The audit chain sequence is unique per organization and links to the previous
  hash.

Concurrency rules:

- Ledger writes for one member may contend on the wallet row. The service must
  lock in a stable order when a transaction touches multiple wallets, to avoid
  deadlocks.
- Matching is serialized per market. The engine locks the market row (or an
  equivalent per-market lock) before reading the book. This deliberately
  limits matching throughput per market in exchange for simple correctness.
- Governance execution locks the proposal row and checks status, so a proposal
  cannot execute twice.
- Audit sequence allocation locks the organization's `audit_heads` row.

External effects, such as sending email or publishing an export, happen after
commit and must be idempotent. The outbox table exists for this purpose.

## 9. Ledger model

Every transaction is double-entry: the sum of entries is zero.

- Transfer: source wallet negative, destination wallet positive. Supply is
  unchanged.
- Issuance: `ISSUANCE_CONTROL` negative, destination wallet positive. Supply
  increases.
- Retirement: source wallet negative, `RETIREMENT_CONTROL` positive. Supply
  decreases.
- Escrow hold: member wallet negative, escrow wallet positive. Supply is
  unchanged; funds are not circulating but remain in the ledger.
- Escrow release: escrow wallet negative, seller or member wallet positive.
- Trade: buyer wallet negative for price times quantity, seller wallet
  positive for the same amount. The goods leg is recorded in
  `market_holdings`, not as a DC entry.
- Asset acquisition: `ISSUANCE_CONTROL` negative, selling member positive,
  with the asset and valuation records linked to the transaction.

Supply is the sum of `MEMBER`, `TREASURY`, and `ESCROW` wallet balances.
Control accounts are excluded because they are the contra side of issuance and
retirement. See [ECONOMIC_MODEL.md](../economics/ECONOMIC_MODEL.md).

## 10. Matching engine

The marketplace is a continuous double auction for club-recognized goods
priced in DC.

Design rules:

- Limit orders only. No market orders.
- Price-time priority: better price first; at equal price, earlier order first.
- Trades execute at the resting order's price.
- Partial fills allowed. An order has `remaining` and `escrow_remaining`.
- No DC/USD pair. USD reference values are used for valuation and index
  observations, not for trading.
- Self-trade prevention. When an incoming order would match the same member's
  resting order, the engine skips that resting order without consuming it and
  continues down the book. The resting order remains open.
- Per-market serialization in PostgreSQL.
- Buy orders escrow DC. Sell orders escrow the market holding quantity.
- Physical goods use escrow until the buyer confirms receipt, or a dispute is
  resolved.
- Auction bids are escrowed; an outbid bid is refunded.

Intended matching transaction:

1. Validate market is active, member is active, price and quantity are positive
   integers, and the member has the required wallet or holding.
2. Begin transaction.
3. Lock the market row.
4. Escrow buy funds or sell holdings.
5. Select opposite-side open orders ordered by price then `created_at` then
   `id`.
6. For each match, compute fill quantity as the minimum of remaining
   quantities.
7. If the resting order belongs to the same member, skip it without consuming
   it and continue.
8. Insert a `trades` row at the resting price, update both orders, write the DC
   ledger transaction, and move holdings.
9. If the incoming order has remaining quantity, insert it as open.
10. Append an audit event and outbox event.
11. Commit.

Failure behavior: any failure rolls back the entire transaction, including
escrow and ledger writes. A trade is never half-settled.

The matching algorithm exists as domain code. The current tree does not contain
the persistence layer, escrow orchestration, or HTTP routes needed for an
end-to-end trade.

## 11. Audit chain

Audit events are append-only and chained per organization.

- `audit_events.seq` is unique per organization.
- `prev_hash` is the previous event's hash, or a defined genesis value.
- `hash` is a digest over the canonical event payload and `prev_hash`.
- `audit_heads` stores the last sequence and hash for fast verification and
  append.
- The writer builds the hash input from a delimited concatenation of the
  previous hash, organization, sequence, actor, event type, reference type,
  reference identifier, canonical timestamp, and canonical JSON payload.
  Changing that format requires a documented migration; otherwise old events
  will fail verification.
- SHA-256 is the digest.

What the chain provides: detection of silent edits or deletions when a
verifier recomputes the chain.

What it does not provide: absolute immutability. A database superuser or
someone with both database and backup control can rewrite events and recompute
the chain. External anchoring, separate append-only storage, or notarization is
future work. The chain is tamper-evident, not tamper-proof.

The current verifier walks events in sequence order and recomputes each hash.
It starts from the first stored event rather than proving the chain against the
genesis value, and it does not compare the final hash with `audit_heads`. It
also checks only a bounded number of events per call. Those are verification
gaps, not evidence that the chain is anchored. See
[KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md).

Auditors can request a verification run. The verifier must be read-only and
must report the first mismatch, sequence, and affected organization.

## 12. Organization isolation

Each organization is a separate economy.

- Every organization-owned table has `organization_id`.
- Sessions belong to a member, and the member belongs to one organization.
- Repository methods require an organization scope. A query without one is a
  defect.
- Resource identifiers from another organization are rejected as not found,
  not as a permission error that reveals existence.
- Wallets, markets, proposals, and audit chains are per organization.
- There is no cross-organization transfer, shared market, or shared index.
- `organizations.deployment_profile` is `LIVE` or `GAME_SIMULATION`.
- `ledger_transactions.simulated` and `assets.simulated` mark simulated
  records.

Database row-level security is a possible defense-in-depth layer but is not
claimed as implemented. Application-level scoping is mandatory regardless.
See [CLASSROOM_MODE.md](../classroom/CLASSROOM_MODE.md).

## 13. Deployment topology

First-version reference topology:

```
Internet
   |
   v
Reverse proxy (TLS, request size limits, security headers)
   |
   v
dcms-server (single process, loopback or private network)
   |
   v
PostgreSQL (primary)
   |
   +-- encrypted backups
   +-- optional read replica for reporting (planned)
```

Properties:

- One application process. Horizontal scaling is possible only after session
  and matching concurrency are reviewed; per-market serialization still applies.
- No Redis, message broker, or external queue in the first version. The outbox
  table covers asynchronous work.
- PostgreSQL backups must be tested by restore, not only by taking them.
- The application should run behind TLS. Plain HTTP is acceptable only on
  loopback for development.
- Logs and metrics are operational data and may contain personal data; apply
  retention limits.

Live and simulation organizations can share a database instance but must not
share an economy. A deployment that handles real student data or real assets
requires the reviews listed in [SECURITY.md](../../SECURITY.md).

## 14. Failure handling

- Database unavailable: the request fails closed. No in-memory balance is
  treated as authoritative.
- Commit failure: the entire command rolls back. The client may retry with the
  same idempotency key.
- Duplicate submission: the idempotency record returns the prior result or a
  conflict, without a second ledger write.
- Audit append failure: the command fails. Financial state must not commit
  without its audit event.
- Outbox delivery failure: the event remains pending and is retried. Financial
  state is already committed; consumers must be idempotent.
- Matching contention: the per-market lock serializes; timeouts return an error
  and no partial state.
- Backup restore: verify the audit chain after restore and record the result.

## 15. Security architecture summary

Controls are described in [THREAT_MODEL.md](../security/THREAT_MODEL.md). The
architectural commitments are:

- Parameterized SQL only.
- Server-side authorization for every command and query.
- Argon2id password hashing through libsodium.
- Opaque server sessions with hashed tokens and CSRF tokens.
- Secure cookie attributes and TLS in production.
- Output encoding and `textContent` for untrusted text; no untrusted HTML.
- No file uploads in the first version.
- Security headers and a content security policy.
- Rate limiting at the application and proxy layers.
- No secrets in source control.

## 16. Known design tradeoffs

| Tradeoff | Why | Consequence |
|---|---|---|
| C++17 and Drogon | Predictable resource use, one native service, explicit control | Slower iteration, memory-safety burden, sanitizer and toolchain complexity |
| PostgreSQL order book | Transactional correctness with ledger settlement in one database | Lock contention per market, lower throughput than an in-memory book |
| Modular monolith | Simple transactions, one deployable, small team | Module boundaries require discipline; extraction later is work |
| Append-only ledger | Auditability and reproducibility | Corrections require reversing entries; storage grows |
| Hash chain | Tamper evidence without external infrastructure | Not absolute immutability; database operator can rewrite |
| Server sessions | Revocation and IE11 compatibility | Database lookup per request; session cleanup required |
| ES5 and IE11 | Support for older school hardware | Retired browser, limited APIs, polyfills, security constraints |
| No DC/USD market | Avoids convertibility and regulatory ambiguity | No market-based price; index is indirect and can be stale |
| No uploads | Reduces attack surface | Evidence and student work must be handled out of band |
| Single PostgreSQL primary | Operational simplicity | No high availability; backup restore is the recovery path |

## 17. Current source tree

Present, unverified:

- CMake build definition and presets.
- Server entry point with configuration, database initialization, static
  frontend serving, health route, migration command, and development seed.
- Integer money type; ledger balance rules and posting service.
- Voting, valuation, matching, and index domain calculations.
- Audit writer and verifier.
- Session lookup, Argon2id/TOTP helpers, CSRF guard, and security headers.
- Schema migrations 001 through 004 and role seed.
- TypeScript frontend source and ES5 build output.
- Operations scripts, Docker files, backup/restore helpers, and CI workflows.

Partial or absent:

- HTTP routes beyond `GET /api/v1/health`.
- Login, logout, and account management endpoints.
- Governance proposal, vote, and execution workflow.
- Bounty, asset, auction, and disclosure workflows.
- Market persistence, escrow orchestration, and trading routes.
- Index observation ingestion, snapshots, and analytics endpoints.
- Audit head anchoring in the verifier.
- Tests and recorded test results.
- Independent security, privacy, legal, and tax review.

See [KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md) and
[NEXT_STEPS.md](../development/NEXT_STEPS.md).

## Related documents

- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Monetary constitution](../economics/MONETARY_CONSTITUTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Development](../development/DEVELOPMENT.md)
- [Decisions](../development/DECISIONS.md)
