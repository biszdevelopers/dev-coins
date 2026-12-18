# Architecture

This document describes the DCMS architecture as implemented and the parts that
remain design only. It reflects the verified build and test record in
[TEST_RESULTS.md](../../TEST_RESULTS.md) dated 2026-12-18.

Status legend:

- **Implemented**: code exists and is reachable through the running system.
- **Tested**: exercised by the recorded unit, API, browser, or simulator suites.
- **Partially tested**: exercised for some paths, roles, or failure modes only.
- **Not tested**: implemented or specified, but no dated result exists.
- **Deferred**: design only or intentionally out of the first version.

Do not read a status label as a certification. Check
[IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md) for the phase-level
record and [SECURITY_STATUS.md](../../SECURITY_STATUS.md) for the security
posture.

## 1. Design goals

1. Correct money handling: integer minor units, balanced double-entry
   transactions, no negative member balances, no silent supply changes.
2. Governed issuance: only the DMC can authorize issuance or retirement, with
   recorded rationale, votes, and effective dates.
3. Auditability: append-only financial records and a per-organization hash
   chain that makes tampering detectable.
4. Small operational footprint: one native service and one PostgreSQL 18 or
   SQLite 3 database, self-hostable on modest hardware.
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
               | parameterized SQL via repositories
               v
+-----------------------------+
| PostgreSQL 18 or SQLite 3   |
| system of record            |
| constraints and triggers    |
+-----------------------------+

Side dependencies:
- libsodium for Argon2id password hashing.
- OpenSSL for TLS-related primitives and hashing support.
```

The server registers the health route directly and every other route family
through Drogon `HttpController` macros in `server/web/controllers`. The API
covers authentication, wallets and transfers, governance, bounties, exchange,
treasury and auctions, index, reports and audit, privacy, and disclosures. The
frontend is served from `frontend/public` when present.

The reverse proxy and TLS termination remain the reference deployment design.
They were not exercised in the verification environment, which ran the server
on loopback over plain HTTP.

## 4. Layers

| Layer | Responsibility | Examples | Status |
|---|---|---|---|
| Presentation | HTTP routes, request parsing, response rendering, browser UI | Drogon controllers, `HttpSupport`, TypeScript pages, admin dashboard | Implemented; API tested by smoke and extended suites; UI tested by Playwright |
| Application | Use-case orchestration, authorization checks, transaction boundaries, idempotency | `AuthService`, `LedgerService`, `GovernanceService`, `ExchangeService`, treasury, index, reports, admin services | Implemented; Tested |
| Domain | Invariants and calculations independent of transport and storage | Money, ledger rules, voting, valuation, matching, index math | Implemented; Tested by 130 GoogleTest cases |
| Infrastructure | Persistence, cryptography, clock, identifiers, audit | Database facade, 45 repositories, migrations, security, audit, configuration | Implemented; Tested for covered paths on PostgreSQL and SQLite |
| Database | Durable state, relational constraints, append-only enforcement | Generated PostgreSQL and SQLite baseline migrations, triggers, indexes | Implemented; Tested by live API flows on both engines and ledger reconciliation |

Dependency rule: presentation depends on application; application depends on
domain and infrastructure interfaces; domain depends on neither. Controllers do
not issue SQL directly; SQL lives in `server/infrastructure/database/repositories`
and named query modules. Domain code does not depend on Drogon types, and
services and controllers use the persistence-neutral `Rows`/`Row`/`Field` view.

## 5. Module map

| Module | Responsibility | Main tables | Status |
|---|---|---|---|
| Identity and sessions | Accounts, password hashes, roles, sessions, CSRF tokens, MFA | `members`, `roles`, `member_roles`, `sessions` | Implemented; Tested (login, logout, MFA lifecycle, throttle) |
| Organizations | Tenant boundary, deployment profile, settings | `organizations`, `organization_settings` | Implemented; Tested for login scoping and cross-organization denial; classroom CLI implemented, not in the recorded suites |
| Ledger | Wallets, transactions, entries, control accounts, escrow holds | `wallets`, `ledger_transactions`, `ledger_entries` | Implemented; Tested |
| Governance | Proposals, votes, thresholds, execution, envelopes, deadlines, evaluator seats | `monetary_proposals`, `governance_votes` | Implemented; Tested |
| Bounties | Listings, teams, milestones, submissions, reviews, defences, verification records, reward grants | `bounties`, `submissions`, `reviews`, `bounty_defences`, `submission_verifications`, `reward_grants` | Implemented; Tested |
| Assets | Inventory, valuations, acquisitions, custody, condition, depreciation, disposal | `assets`, `asset_valuations`, `asset_acquisitions`, `asset_events`, `asset_disposals` | Implemented; Tested |
| Markets | Markets, holdings, orders, trades, escrow | `markets`, `market_holdings`, `orders`, `trades`, `escrows` | Implemented; Tested |
| Auctions | Asset auctions and bid escrow | `auctions`, `auction_bids`, `escrows` | Implemented; Tested, including scheduler close |
| Index and analytics | Basket versions, observations, snapshots, indicators | `index_baskets`, `index_basket_items`, `index_observations`, `index_snapshots` | Implemented; Tested; no external market calibration |
| Audit | Audit events, chain head, verification | `audit_events`, `audit_heads` | Implemented; Tested |
| Disclosures and disputes | Published disclosures, complaints, escrow disputes | `disclosures`, `complaints`, `dispute_cases` | Implemented; Tested |
| XP and Archive | Provenance, conversion, cards, pulls, market, achievements | `xp_events`, `card_definitions`, `card_instances`, `achievements` | Implemented; Tested |
| Build Lab | Scenarios, decks, sessions, actions, checkpoints, rewards | `game_scenarios`, `game_sessions`, `game_actions`, `game_checkpoints` | Implemented; Tested |
| Atlas | Regions, chapters, challenges, progress, versions, seasons | `atlas_regions`, `atlas_chapters`, `atlas_challenges`, `atlas_progress` | Implemented; Tested |
| AI subsidy | Model prices, usage claims, review, settlement, appeals | `ai_models`, `ai_claims`, `ai_claim_appeals` | Implemented; Tested |
| Evidence | Chunked uploads, object storage, quarantine, review | `evidence_uploads`, `evidence_items` | Implemented; Tested; scanner remains human review |
| Treasury commerce | Procurement, inventory-backed shop, orders, disputes | `procurement_categories`, `procurement_suppliers`, `procurement_proposals`, `procurement_requests`, `treasury_shop_items`, `treasury_shop_orders` | Implemented; Tested |
| Service marketplace | Attested listings, DC escrow, delivery, completion, disputes | `service_listings`, `service_orders`, `escrows` | Implemented; Tested |
| Printing | Editions, production, batches, delivery, reprints | `print_editions`, `print_orders` | Implemented; Tested; production stays disabled until authorized |
| Sanctions | Warnings, restrictions, suspensions, appeals, expiry | `member_sanctions` | Implemented; Tested |
| Community objectives | Verified collective goals and one-time rewards | `community_objectives`, `community_objective_rewards` | Implemented; Tested |
| Profiles and mastery | Consent-controlled profiles, stages, leaderboard | `members` profile columns, `mastery_tracks`, `member_mastery` | Implemented; Tested |
| Abuse review | Reviewable duplicate, circular, and resale signals | `abuse_flags` | Implemented; Tested for duplicate evidence |
| Reliability | Idempotency records, outbox events, schedulers | `idempotency_keys`, `outbox_events` | Implemented; Tested for transfers, orders, and WebSocket delivery |
| Simulation | Isolated classroom economies | Organization profile plus `simulated` flags | Implemented CLI and seeded workflow; organization isolation tested, classroom flow not in the recorded suites |

## 6. Request flow

Actual flow for a state-changing request:

1. TLS terminates at a reverse proxy in the reference deployment. The proxy
   forwards to the application on a private interface. The verification
   environment used loopback HTTP without a proxy.
2. Drogon routes the request to a controller registered by `METHOD_LIST_BEGIN`
   in its header, or to the health handler in `apps/server/main.cpp`.
3. The controller reads the session cookie. Only a hash of the session token is
   stored in `sessions`; the raw token is not persisted.
4. The session is checked for expiry and status. Expired or revoked sessions
   are rejected.
5. For state-changing requests, the controller verifies the `x-csrf-token`
   header against the session record. The session cookie also uses
   `SameSite=Strict`, but authorization does not rely on it alone because the
   IE11 baseline cannot support the full modern cookie model.
6. Authorization runs server-side: role check, organization scope, MFA where
   required, and resource ownership. Deny by default. Client-side hiding is
   never an authorization control.
7. Input is validated and normalized at the boundary. Money is parsed into
   minor units. Identifiers are checked for the expected type and organization.
   JSON content type is required where the endpoint accepts a body.
8. The application service opens one database transaction, or joins the
   caller's transaction when the use case composes other services.
9. The service applies domain rules, writes ledger entries, updates state,
   appends an audit event, and records an idempotency key when the command
   accepts one. The outbox table is reserved for future asynchronous work; no
   producer or consumer runs in this version.
10. The transaction commits. Deferred constraints verify that each ledger
    transaction is balanced and that member balances are not negative.
11. The response is rendered without secrets or internal identifiers that the
    caller is not authorized to see. Errors are generic at the boundary and
    detailed only in server logs.

Read-only requests follow the same authentication, authorization, and
organization-scoping steps, without a write transaction.

The server sets a 1 MiB request body limit and adds `X-Content-Type-Options`,
`X-Frame-Options`, `Referrer-Policy`, and `Content-Security-Policy` on every
response. `Strict-Transport-Security` is added when secure cookies are enabled.

Login throttling is 5 failed attempts per 5 minutes per IP and username. It is
an in-process limiter, so it resets on restart and is not shared across
processes. There is no global request limiter.

## 7. Database authority

PostgreSQL 18 or SQLite 3 is the system of record. There is no separate
in-memory source of truth for balances, orders, or governance state. The same
executable selects the engine from `DCMS_DATABASE_URL` or `DCMS_DATABASE_PATH`;
SQLite is the single-node option, while PostgreSQL supports row-level lock
contention across concurrent requests.

Migrations are applied by `dcms-server --migrate`. The runner records each file
in `schema_migrations` and applies each migration in its own transaction. The
PostgreSQL files live in `database/migrations-postgres` and the SQLite files in
`database/migrations-sqlite`; both are installed under `share/dcms/` in release
archives. Integer primary keys are used internally and serialized as strings on
the HTTP wire; polymorphic reference columns remain text on both engines.

Key rules enforced in the schema:

- Every organization-owned row carries `organization_id`.
- `wallets.balance` is a cache of ledger entries, updated by the
  `ledger_entries_apply` trigger after each entry insert.
- A `wallets_non_negative` trigger rejects negative balances except for the
  `ISSUANCE_CONTROL` and `RETIREMENT_CONTROL` wallets, which are contra
  accounts and are expected to carry negative or positive balances
  respectively.
- `ledger_entries` rejects updates and deletes through the
  `forbid_mutation` trigger. `ledger_transactions` rejects deletes.
- `ledger_transactions_balance` requires at least two entries and a zero sum at
  commit. On PostgreSQL it is a deferrable constraint trigger; SQLite cannot
  defer that check to commit, so the ledger service asserts the same invariant
  inside every transaction on both engines.
- `audit_events` rejects updates and deletes.
- `orders` has a partial index for the open book by market, side, status,
  price, and creation time.
- `trades` enforces `buyer_id <> seller_id`.
- `idempotency_keys` is keyed by organization, member, scope, and key.

Application code must not bypass these constraints. Direct SQL fixes that
disable triggers or edit append-only tables are prohibited. Database row-level
security is not implemented; organization scoping is enforced in application
code and reinforced by foreign keys and constraints.

## 8. Transaction boundaries

The boundary is one command, one transaction.

Within a single transaction:

1. Authorization-relevant reads and writes.
2. Domain validation.
3. Ledger transaction plus entries.
4. Wallet balance updates through trigger.
5. Audit event append and chain head update.
6. Idempotency record, if the command accepts an idempotency key.
7. Outbox event, if asynchronous work is added later.

Commit-time checks:

- The ledger transaction sums to zero and has at least two entries.
- No member, treasury, or escrow wallet is negative.
- The audit chain sequence is unique per organization and links to the previous
  hash.

Concurrency rules:

- Ledger writes for one member may contend on the wallet row. Services lock
  wallets in a stable order when a transaction touches multiple wallets, to
  avoid deadlocks.
- Matching is serialized per market. The engine locks the market row before
  reading the book, then locks resting orders, wallets, and holdings in a
  deterministic order. This deliberately limits matching throughput per market
  in exchange for simple correctness.
- Governance execution locks the proposal row and checks status, so a proposal
  cannot execute twice. Execution happens in the same transaction as the vote
  that closes an approved proposal.
- Audit sequence allocation locks the organization's `audit_heads` row.
- Duplicate order and transfer submissions are rejected or resolved through
  idempotency records and row locks. The concurrent double-spend race is
  covered by the extended suite.

External effects, such as sending email or publishing an export, are not part
of the current version. The outbox table exists for future work; a future
producer must write it in the same transaction and a consumer must be
idempotent.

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
- Bounty reward: funding wallet negative, recipient wallet positive, linked to
  the reward grant and envelope consumption.

Supply is the sum of `MEMBER`, `TREASURY`, and `ESCROW` wallet balances.
Control accounts are excluded because they are the contra side of issuance and
retirement. See [ECONOMIC_MODEL.md](../economics/ECONOMIC_MODEL.md).

The reports supply endpoint exposes reconciliation fields, including
`unbalanced_transactions` and `wallet_cache_mismatches`. The smoke suite
asserts both are zero after its live flows.

## 10. Matching engine

The marketplace is a continuous double auction for club-recognized goods
priced in DC.

Implemented rules:

- Limit orders only. No market orders.
- Price-time priority: better price first; at equal price, earlier order first.
- Trades execute at the resting order's price.
- Partial fills allowed. An order has `remaining` and `escrow_remaining`.
- No DC/USD pair. USD reference values are used for valuation and index
  observations, not for trading.
- Self-trade prevention. When an incoming order would match the same member's
  resting order, the engine skips that resting order without consuming it and
  continues down the book. The resting order remains open.
- Per-market serialization in the database (row locks on PostgreSQL; the single
  writer lock on SQLite).
- Buy orders escrow DC. Sell orders escrow the market holding quantity.
- Physical goods use escrow until the buyer confirms receipt, or a dispute is
  resolved.
- Auction bids are escrowed; an outbid bid is refunded.

Matching transaction:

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
10. Append an audit event.
11. Commit.

Failure behavior: any failure rolls back the entire transaction, including
escrow and ledger writes. A trade is never half-settled.

The matching path is implemented end to end and covered by the smoke and
extended suites: order placement, partial fills, cancel, self-trade
prevention, escrow, and a concurrent double-spend race. Order books refresh in
the browser by 10-second polling; live push is deferred.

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
someone with both database and control can rewrite events and recompute the
chain. Signed periodic snapshots, external anchoring, separate append-only
storage, and notarization are deferred. The chain is tamper-evident, not
tamper-proof.

The verifier is read-only and:

1. Starts from the defined genesis hash and sequence 1, not the first stored
   event.
2. Checks sequence continuity.
3. Recomputes each hash from the stored fields.
4. Compares the final computed hash with `audit_heads.last_hash` when the scan
   reaches `head_seq`.

The scan is bounded: default 1000 events, maximum 10000 per call. The report
returns `chain_complete = false` when the head lies beyond the scanned prefix,
so a truncated scan cannot be mistaken for a full verification. Verifying an
organization with more than 10000 events requires a paginated or offline run.
See [KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md).

Auditors can request a verification run through the audit endpoint. The
verifier reports validity, the first invalid sequence, and whether the scan
reached the head.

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
- When the same username exists in more than one organization, login requires
  `organization_slug` and otherwise returns 409 `ORGANIZATION_REQUIRED`.

Application-level scoping is mandatory and is covered by the smoke suite:
wallet IDOR, cross-organization access, and privilege escalation are tested.
Database row-level security is a possible defense-in-depth layer but is not
implemented. See [CLASSROOM_MODE.md](../classroom/CLASSROOM_MODE.md).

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
PostgreSQL 18 (primary)  or  SQLite 3 (local file in WAL mode)
   |
   +-- encrypted backups
   +-- optional read replica for reporting (deferred on PostgreSQL)
```

Properties:

- One application process. Horizontal scaling is possible only after session
  state and matching concurrency are reviewed; per-market serialization still
  applies.
- No Redis, message broker, or external queue in the first version. The outbox
  table is reserved for asynchronous work and currently unused.
- PostgreSQL backups must be tested by restore, not only by taking them. The
  scripts exist; a restore against a live restored instance has not been
  executed.
- The application should run behind TLS. Plain HTTP is acceptable only on
  loopback for development. The recorded tests used loopback HTTP.
- Logs and metrics are operational data and may contain personal data; apply
  retention limits.
- No high availability or multi-region deployment is implemented.

Live and simulation organizations can share a database instance but must not
share an economy. A deployment that handles real student data or real assets
requires the reviews listed in [SECURITY.md](../../SECURITY.md) and
[SECURITY_STATUS.md](../../SECURITY_STATUS.md).

## 14. Failure handling

- Database unavailable: the request fails closed. No in-memory balance is
  treated as authoritative.
- Commit failure: the entire command rolls back. The client may retry with the
  same idempotency key where the command accepts one.
- Duplicate submission: the idempotency record returns the prior result or a
  conflict, without a second ledger write.
- Audit append failure: the command fails. Financial state must not commit
  without its audit event.
- Outbox delivery failure: not applicable yet; no consumer runs.
- Matching contention: the per-market lock serializes; timeouts return an error
  and no partial state.
- Duplicate order or transfer: row locks plus idempotency records prevent a
  double spend. The extended suite exercises a concurrent double-spend race.
- Backup restore: verify the audit chain after restore and record the result.
  This drill is not yet performed for a live restored instance.

## 15. Security architecture summary

Controls are described in [THREAT_MODEL.md](../security/THREAT_MODEL.md) and
the verified subset in [SECURITY_STATUS.md](../../SECURITY_STATUS.md). The
architectural commitments are:

- Parameterized SQL only.
- Server-side authorization for every command and query.
- Argon2id password hashing through libsodium.
- Opaque server sessions with hashed tokens and CSRF tokens.
- Secure cookie attributes; `SameSite=Strict` plus a CSRF token.
- Output encoding and `textContent` for untrusted text; no untrusted HTML.
- No file uploads in the first version.
- Security headers and a content security policy.
- Login throttling at the application layer and optional proxy-level limits.
- No secrets in source control.

TLS, global application rate limiting, and an independent security review are
not in place. Do not describe the system as hardened for public internet
exposure.

## 16. Known design tradeoffs

| Tradeoff | Why | Consequence |
|---|---|---|
| C++17 and Drogon | Predictable resource use, one native service, explicit control | Slower iteration, memory-safety burden, sanitizer and toolchain complexity |
| PostgreSQL or SQLite order book | Transactional correctness with ledger settlement in one database | Lock contention per market on PostgreSQL; writers serialize on SQLite |
| Synchronous database calls | Simple code and transaction boundaries | Each request occupies a thread while waiting on the database; throughput is bounded |
| Modular monolith | Simple transactions, one deployable, small team | Module boundaries require discipline; extraction later is work |
| Append-only ledger | Auditability and reproducibility | Corrections require reversing entries; storage grows |
| Hash chain | Tamper evidence without external infrastructure | Not absolute immutability; database operator can rewrite; no signed snapshots |
| Server sessions | Revocation and IE11 compatibility | Database lookup per request; session cleanup required |
| ES5 baseline | Support for older school hardware | IE11 is retired and was not run; limited APIs and polyfills |
| No DC/USD market | Avoids convertibility and regulatory ambiguity | No market-based price; index is indirect and can be stale |
| No uploads | Reduces attack surface | Evidence and student work must be handled out of band |
| Single PostgreSQL primary or local SQLite file | Operational simplicity | No high availability; backup restore is the recovery path |
| 10-second polling | No WebSocket server to operate | Live data lags up to 10 seconds; extra requests |
| Manual auction close | No scheduler process in the first version | An operator must close each auction; no automatic expiry |

## 17. Current source tree

Implemented and tested (see [TEST_RESULTS.md](../../TEST_RESULTS.md)):

- CMake build definition and presets; server entry point with configuration,
  database initialization, static frontend serving, health route, migration
  command, and development seed.
- Drogon controllers for auth and sessions, MFA, members, wallets, transfers,
  governance, bounties, exchange, treasury and auctions, index, reports,
  audit, privacy, disclosures, and complaints.
- Integer money type; ledger balance rules and posting service; double-entry
  ledger with control accounts and escrow.
- Voting, valuation, matching, and index domain calculations.
- Audit writer and anchored verifier.
- Argon2id and TOTP helpers, session lookup, CSRF guard, login rate limiter,
  and security headers.
- Schema migrations for PostgreSQL and SQLite under `database/migrations-postgres`
  and `database/migrations-sqlite`, covered by the 357-registration CTest suite and
  both-engine HTTP suites.
- TypeScript 5.9.3 frontend source and ES5 Rollup IIFE build output.
- Operations scripts, Docker files, backup/restore helpers, the legacy PostgreSQL
  transfer tool, restore drill, and CI and release workflow definitions. The
  GitHub Actions Linux and Windows release jobs build, test, checksum, and
  publish tagged artifacts.
- GoogleTest unit and security tests, Python smoke and extended suites,
  Playwright browser tests, and the deterministic simulator self-test.

Implemented but not covered by the recorded suites:

- Classroom CLI and the seeded classroom workflow.
- Outbox table. No producer or consumer exists.

Not tested or deferred:

- IE11 runtime. The bundle is ES5-parse verified; IE11 is retired.
- ASan, UBSan, TSan, static analysis, dependency scans, and load tests.
- Backup restore against a live restored instance.
- TLS and a production reverse proxy deployment.
- Independent security, privacy, legal, and tax review.
- Signed periodic audit snapshots and external anchoring.
- WebSocket live updates.
- Automatic auction close.
- Database row-level security.
- High availability and multi-region deployment.
- External calibration of the index against market data.

See [KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md),
[NEXT_STEPS.md](../development/NEXT_STEPS.md), and
[IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md).

## Related documents

- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Monetary constitution](../economics/MONETARY_CONSTITUTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Development](../development/DEVELOPMENT.md)
- [Decisions](../development/DECISIONS.md)
