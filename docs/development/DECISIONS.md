# Architecture Decisions

This file records architecture decisions in a lightweight ADR format. A
decision can be accepted while part of its implementation is incomplete.
Status labels follow [IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md):
implemented, tested, partially tested, not tested, and deferred.

| ID | Decision | Status |
|---|---|---|
| ADR-001 | C++17 with Drogon | Accepted; implemented and tested |
| ADR-002 | PostgreSQL as system of record and order book | Accepted; implemented and tested |
| ADR-003 | Integer minor units for money | Accepted; implemented and tested |
| ADR-004 | Server-side sessions | Accepted; implemented and tested; login throttling is login-only |
| ADR-005 | ES5 and IE11 frontend baseline | Accepted; ES5 build and browser behavior tested; IE11 runtime not tested |
| ADR-006 | Weighted median DCPI | Accepted; implemented and tested; no external market calibration |
| ADR-007 | Modular monolith | Accepted; implemented; boundaries partially tested |
| ADR-008 | Append-only double-entry ledger | Accepted; implemented and tested |
| ADR-009 | Hash-chain audit | Accepted; implemented and tested; bounded scan and no signed snapshots |
| ADR-010 | No DC/USD market | Accepted; implemented |
| ADR-011 | Organization-level simulation isolation | Accepted; API scoping tested; classroom CLI implemented, not in the recorded suites |
| ADR-012 | IE11 is not a runtime target | Accepted; ES5 retained, IE11 runtime not a target |
| ADR-013 | Single PostgreSQL primary for club scale | Accepted; restore drill is the recovery path |
| ADR-014 | Application-enforced tenant isolation without RLS | Accepted; cross-organization tests pass |
| ADR-015 | Evidence scanning is an operator-configured external command | Accepted; built-in adapter with quarantine |
| ADR-016 | Print-vendor integration uses an explicit export and carrier fields | Accepted; internal fulfillment complete |
| ADR-017 | External audits are deployment gates | Accepted; external review remains open |
| ADR-018 | Dual PostgreSQL and SQLite backends with integer identities | Accepted; both engines pass the HTTP and subsystem suites; repository extraction is complete |

## ADR-001: C++17 with Drogon

**Status:** Accepted. The CMake build, server, simulator, and test executables
are implemented. The dev preset build and test run are recorded for
2026-12-01. Sanitizer and static-analysis results are not recorded.

**Context:** DCMS needs a self-hostable service with predictable resource use,
a single deployable binary, and direct access to PostgreSQL. The expected scale
is one club or classroom, not a public exchange.

**Decision:** Use C++17 and the Drogon HTTP framework. Compile with warnings
enabled and no compiler extensions. Build one core library and one server
executable.

**Consequences:**

- Positive: low runtime overhead, explicit control over memory and
  concurrency, one binary to deploy.
- Negative: slower iteration than a managed language, memory-safety risk,
  heavier toolchain, fewer contributors.
- Required: sanitizers, static analysis, code review, and tests for parsers and
  money code.
- Revisit if contributor velocity or memory-safety defects become unacceptable.

## ADR-002: PostgreSQL as system of record and order book (extended by ADR-018 for SQLite)

**Status:** Accepted. Schema, ledger posting, matching, escrow, and routes are
implemented and covered by the smoke and extended suites. Throughput has not
been load tested.

**Context:** The ledger, governance records, orders, trades, and audit events
must be consistent. A separate in-memory order book would create a second
source of truth and a reconciliation problem.

**Decision:** Store all durable state in PostgreSQL. Keep open orders in the
`orders` table and match them under a per-market lock. Use database constraints
for balance, append-only, and uniqueness invariants.

**Consequences:**

- Positive: one transactional boundary for matching, settlement, ledger, and
  audit; simpler recovery; strong constraints.
- Negative: per-market lock limits matching throughput; database CPU and I/O
  become the bottleneck; queries must be indexed carefully.
- Follow-up: measure peak order rate; consider partitioning or an in-memory
  book only if the measured load requires it. No load test is recorded yet.

## ADR-003: Integer minor units for money

**Status:** Accepted. `Money` is implemented and covered by unit tests,
including parse, format, overflow, and negative-value cases.

**Context:** Binary floating point cannot represent decimal money exactly.
Rounding errors in a ledger are unacceptable, and supply must reconcile.

**Decision:** Store DC as `int64` minor units, with 1 DC = 100 minor units.
Store USD as `int64` cents. Parse decimal text into minor units at the
boundary. Reject more than two decimal places. Use integer arithmetic for
settlement. Round issuance down.

**Consequences:**

- Positive: exact balances, reproducible sums, no floating-point drift.
- Negative: every display and input path must convert; fractional minor units
  cannot be represented; large values need overflow checks.
- Follow-up: property tests for parse, format, overflow, and negative values.
  Unit tests for these cases are recorded; property-based tests are deferred.

## ADR-004: Server-side sessions

**Status:** Accepted. Session table, lookup, cookie helper, login, logout, MFA,
and CSRF checks are implemented and tested. Login throttling is 5 failures per
5 minutes per IP and username. Rotation on privilege change and logout-all are
deferred.

**Context:** The frontend baseline includes IE11, which limits modern cookie
and token patterns. Sessions must be revocable after a role change or incident.

**Decision:** Use opaque random session tokens. Store only a hash of the token
in PostgreSQL, with member, expiry, CSRF token, IP, and user agent. Use secure,
HTTP-only cookies. Require a session-bound CSRF token for state-changing
requests. Do not rely on `SameSite` alone.

**Consequences:**

- Positive: revocation, simple browser support, no JWT key rotation problem.
- Negative: a database lookup per request; session cleanup required; cookie
  handling must be reviewed for IE11.
- Follow-up: session rotation on privilege change; logout-all; idle timeout.
  Login rate limiting is implemented at 5 failures per 5 minutes per IP and
  username.

## ADR-005: ES5 and IE11 frontend baseline

**Status:** Accepted. TypeScript source and ES5 Rollup IIFE output are
implemented. The bundle passes the ES5 parse and forbidden-runtime scan, and
Playwright passes in headless Chromium at desktop width and 375px. IE11 runtime
was not tested; IE11 is retired.

**Context:** Some school and club hardware may run old browsers. The project
wants a small, dependency-light interface that works without a framework.

**Decision:** Write TypeScript 5.9.3, compile to ES5, bundle with Rollup as an
IIFE, use `XMLHttpRequest`, and avoid a framework. Use `textContent` for
untrusted text. Keep the interface small and progressive.

**Consequences:**

- Positive: broad compatibility on old machines, small bundle, fewer
  dependencies.
- Negative: IE11 is retired and receives no security updates; modern APIs are
  unavailable; polyfills add weight; accessibility and testing are harder;
  security headers and cookies must accommodate old behavior.
- Required: do not expose IE11 clients to the public internet without controls;
  plan a modern baseline; keep the UI simple.
- Revisit when the deployment no longer needs IE11.

## ADR-006: Weighted median DCPI

**Status:** Accepted. Weighted median, Fisher, VWAP, TWAP, Gini, HHI, coverage,
observation ingestion, and snapshots are implemented. Unit tests and the
verified index path are recorded. The index has not been calibrated against an
external market.

**Context:** A thin marketplace produces noisy prices and outliers. A simple
mean or last trade would be easy to manipulate and would misrepresent a typical
trade.

**Decision:** Compute DCPI as the lower weighted median of `r_i = USD value /
DC price` over a rolling 30-day window. Split category weights across included
observations. Require minimum trades, categories, and members. Publish a stale
flag and observation counts when the minimums are not met. If cumulative
weight lands exactly on half, use the lower observation rather than
interpolating.

**Consequences:**

- Positive: robust to a single outlier; reflects the typical observed trade;
  explicit about sample adequacy.
- Negative: lags rapid changes; still manipulable in a thin market; depends on
  USD reference values; not a conversion rate.
- Required: disclose the method and the stale status; block formula issuance
  when stale unless a fallback is approved.

## ADR-007: Modular monolith

**Status:** Accepted. Server, domain, application, infrastructure, and web
folders are implemented. Controllers call application services rather than
issuing SQL. Module boundaries are reviewed by convention, not enforced by a
test.

**Context:** The system is small, the team is small, and most operations need
one transaction across ledger, governance, market, and audit. Microservices
would add network failures and distributed consistency problems.

**Decision:** Build one deployable with modules that have explicit boundaries:
identity, organizations, ledger, governance, bounties, assets, markets,
auctions, index, audit, disclosures, and reliability. Modules communicate
through application services, not by reaching into each other's tables.

**Consequences:**

- Positive: simple deployment, one transaction, easier local development.
- Negative: coupling can creep in; module boundaries need review; independent
  scaling is not possible.
- Follow-up: enforce dependency direction; extract a module only when a
  measured need appears.

## ADR-008: Append-only double-entry ledger

**Status:** Accepted. Tables, triggers, ledger domain rules, posting service,
and routes are implemented and tested. Transfers, issuance, retirement,
escrow, trades, and rewards are exercised by the smoke and extended suites.

**Context:** Members and auditors must be able to trust balances. Edits or
deletes would make reconciliation and investigation unreliable.

**Decision:** Record every financial movement as a balanced double-entry
transaction. Reject updates and deletes on ledger entries. Reject deletes on
transactions. Require at least two entries and a zero sum at commit. Use
control accounts for issuance and retirement. Forbid negative member balances.

**Consequences:**

- Positive: auditable, reproducible balances; supply reconciles; mistakes are
  corrected by reversing entries.
- Negative: corrections are more work; schema changes are constrained; storage
  grows; all writes must go through the ledger service.
- Follow-up: tests for every transaction kind and for concurrent posting.
  Transfers, issuance, retirement, escrow, trades, rewards, and a concurrent
  double-spend race are recorded.

## ADR-009: Hash-chain audit

**Status:** Accepted. Tables, writer, anchored verifier, and the audit endpoint
are implemented. The verifier starts at genesis, checks sequence continuity,
recomputes hashes, and compares the head hash when the scan reaches the head.
The scan is bounded at 10000 events per call, and signed periodic snapshots are
deferred.

**Context:** Append-only tables prevent ordinary updates, but a database
operator could still rewrite rows. The project needs a cheap way to detect
silent edits.

**Decision:** Chain audit events per organization with `seq`, `prev_hash`, and
`hash`, anchored by `audit_heads`. Use a canonical payload serialization and
SHA-256. Provide a read-only verifier for auditors.

**Consequences:**

- Positive: detects edits and deletions when verified against a trusted head;
  no external infrastructure required.
- Negative: not absolute immutability; a database operator can recompute the
  chain; canonicalization must be stable across versions.
- Follow-up: document the canonical form; consider external anchoring or a
  separate append-only sink. Canonical JSON and hash construction have unit
  tests; signed periodic snapshots and external anchoring are deferred.

## ADR-010: No DC/USD market

**Status:** Accepted. No DC/USD pair is implemented. Goods trade in DC; USD
reference values feed valuation and index observations only.

**Context:** A DC/USD pair would imply convertibility and could create
securities, money transmission, or commodity regulatory exposure. The project
does not custody USD or promise redemption.

**Decision:** Trade only club-recognized goods priced in DC. Use USD reference
values for valuation and index observations, not for trading. Publish DCPI as
an indicative index, not an exchange rate.

**Consequences:**

- Positive: avoids a direct conversion mechanism and the associated claims.
- Negative: no market-based price discovery for DC; DCPI is indirect and can be
  stale; members cannot convert DC to USD through the system.
- Required: do not describe DCPI as a conversion promise; legal review before
  any change to this decision.

## ADR-011: Organization-level simulation isolation

**Status:** Accepted. Organization profile, simulated flags, classroom CLI,
and UI labels are implemented. Cross-organization denial is covered by the
smoke suite. A full classroom exercise and live-to-simulation boundary audit
are not part of the recorded suites.

**Context:** Classroom simulations need realistic behavior without mixing
simulated balances, assets, or trades into live records. A flag on individual
rows alone is not enough if queries forget it.

**Decision:** Use a separate organization with `deployment_profile =
'GAME_SIMULATION'` for each simulation. Mark simulated ledger transactions and
assets. Exclude simulation organizations from live indexes and disclosures.
Require a new organization and ledger to move to live; never convert by
changing a flag.

**Consequences:**

- Positive: clear boundary; separate audit chain and governance; safe teaching
  environment.
- Negative: some duplication of setup; cross-class reporting must aggregate
  carefully; a mistaken profile change is a serious incident.
- Follow-up: authorization tests for cross-organization access and simulation
  exclusion.

## ADR-012: IE11 is not a runtime target

**Status:** Accepted.

**Context:** The specification names IE11 and newer. Microsoft retired IE11 in
2022 and the development environment cannot run it. The frontend still compiles
to ES5 and passes the ES5 parse and forbidden-API scan.

**Decision:** Keep the ES5 output and the legacy-safe DOM code, but do not claim
IE11 runtime compatibility. Supported browsers are current Chromium, Edge,
Firefox, and Safari. A deployment that genuinely needs IE11 must fund a real
runtime test and accept that IE11 receives no security updates.

**Consequences:** The bundle remains broadly compatible, but the compatibility
claim is limited to tested modern browsers and the ES5 parse result.

## ADR-013: Single PostgreSQL primary for club scale

**Status:** Accepted.

**Context:** DCMS serves 16-30 members. A streaming replica or automatic
failover adds operational complexity that the deployment has not funded.

**Decision:** Operate one primary PostgreSQL server with regular `pg_dump`
backups and a tested restore procedure. The restore drill restores into a
scratch database and starts a second server against it. A manual failover
runbook is documented for an operator who chooses to add a replica later.

**Consequences:** A primary outage stops the service until restore or manual
failover. This is acceptable for the declared scale, not for an
availability-critical deployment.

## ADR-014: Application-enforced tenant isolation without RLS

**Status:** Accepted, with residual risk.

**Context:** Every service scopes queries by `organization_id`, and the
authorization suites cover cross-organization denial. PostgreSQL row-level
security would require a per-request session variable on every pooled
connection, including the many direct read queries, and a second database role.

**Decision:** Keep organization isolation in the application and the tested
query paths. Do not claim row-level security. Add RLS if DCMS becomes a
multi-tenant service with untrusted database clients or a larger operator team.

**Consequences:** A missed `organization_id` predicate remains a code-review
risk. The smoke and extended suites include cross-organization denial, but they
cannot prove the absence of every missing predicate.

## ADR-015: Evidence scanning is an operator-configured external command

**Status:** Accepted.

**Context:** The specification prefers existing system scanning facilities and
requires unscanned files to remain restricted. No scanner is installed in the
development environment.

**Decision:** Evidence uploads stay `NOT_SCANNED` and quarantined until an
administrator configures `DCMS_EVIDENCE_SCANNER` or runs
`dcms-server --scan-evidence <command>`. The command receives the stored object
path and returns zero for a pass. Files are never labelled scanned without a
real command result.

**Consequences:** Human review remains mandatory when no scanner is installed.
A scanner outage leaves uploads quarantined rather than releasing them.

## ADR-016: Print-vendor integration uses an explicit export and carrier fields

**Status:** Accepted.

**Context:** No print vendor or carrier API has been selected.

**Decision:** Provide a production-batch CSV export, carrier, tracking number,
external reference, and shipment timestamp. A vendor-specific API adapter is
added only after a vendor and contract are selected.

**Consequences:** The internal fulfillment workflow is complete; sending the CSV
to a vendor and importing carrier events remain operator steps.

## ADR-017: External audits are deployment gates

**Status:** Accepted.

**Context:** Independent security, privacy, legal, and tax reviews require
people outside the project.

**Decision:** The software provides the evidence and checklists, but cannot
perform those reviews. A live deployment must record the reviewer, scope, date,
and findings before claiming compliance.

**Consequences:** This repository can be technically complete while those
reviews remain open. They are not represented as passed.

## ADR-018: Dual PostgreSQL and SQLite backends

**Status:** Accepted. Both engines pass the smoke, feature, and subsystem HTTP
suites. The repository extraction described below is complete.

**Context:** A club or classroom deployment should not need a database service,
a database password, or a dump/restore toolchain. PostgreSQL remains the right
choice when several processes write or the database lives on another host.

**Decision:** The server supports both engines through one binary, chosen by
`DCMS_DATABASE_PATH` (SQLite) or `DCMS_DATABASE_URL` (PostgreSQL). Both schemas
are generated from one catalog and use `bigint` identity primary keys,
serialized as strings on the wire. A `Db` facade translates PostgreSQL SQL into
SQLite, binds parameters by their original `$n` number, and caches the
translation. Polymorphic reference columns stay text because they point at
entities with different key types. Migrations live in
`database/migrations-postgres` and `database/migrations-sqlite`.

**Consequences:** SQLite serializes writers; the PostgreSQL pool remains the
multi-writer path. The ledger's deferred balance assertion is enforced in the
service layer on SQLite, backed by the integrity suite. Existing UUID-keyed
PostgreSQL databases need the export/import path rather than an in-place
conversion. SQL now lives in 45 repositories and named query modules; services
and controllers contain neither raw SQL nor Drogon row/result types.

## Related documents

- [Architecture](../architecture/ARCHITECTURE.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Governance](../governance/GOVERNANCE.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Development](DEVELOPMENT.md)
