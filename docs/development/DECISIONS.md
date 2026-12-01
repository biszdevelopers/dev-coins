# Architecture Decisions

This file records architecture decisions in a lightweight ADR format. A
decision can be accepted while its implementation is incomplete. Check the
source tree before assuming a decision is implemented.

| ID | Decision | Status |
|---|---|---|
| ADR-001 | C++17 with Drogon | Accepted, source present; unverified |
| ADR-002 | PostgreSQL as system of record and order book | Accepted, schema and ledger services present; matching persistence planned |
| ADR-003 | Integer minor units for money | Accepted, source present; unverified |
| ADR-004 | Server-side sessions | Accepted, schema, lookup, and cookie helper present; login routes planned |
| ADR-005 | ES5 and IE11 frontend baseline | Accepted, source and build output present; unverified |
| ADR-006 | Weighted median DCPI | Accepted, source present; ingestion planned |
| ADR-007 | Modular monolith | Accepted, source present; boundaries unverified |
| ADR-008 | Append-only double-entry ledger | Accepted, schema triggers and posting service present |
| ADR-009 | Hash-chain audit | Accepted, writer and verifier present; head anchoring incomplete |
| ADR-010 | No DC/USD market | Accepted, design |
| ADR-011 | Organization-level simulation isolation | Accepted, schema and UI labels partial |

## ADR-001: C++17 with Drogon

**Status:** Accepted. CMake, server entry point, and core modules are present;
most HTTP routes are planned.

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

## ADR-002: PostgreSQL as system of record and order book

**Status:** Accepted. Schema, ledger posting, and matching domain present;
market persistence and routes planned.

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
  book only if the measured load requires it.

## ADR-003: Integer minor units for money

**Status:** Accepted. `Money` type present.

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

## ADR-004: Server-side sessions

**Status:** Accepted. Session table, lookup, and cookie helper present; login,
logout, and rotation routes planned.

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
- Follow-up: session rotation on privilege change; logout-all; idle timeout;
  rate limiting on login.

## ADR-005: ES5 and IE11 frontend baseline

**Status:** Accepted. TypeScript source and ES5 build output present;
behavior unverified.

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

**Status:** Accepted. Weighted median and Fisher helpers present; observation
ingestion and snapshots planned.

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
folders are present; module boundaries are not verified by tests.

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

**Status:** Accepted. Tables, triggers, ledger domain rules, and posting
service present; routes and full workflow planned.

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

## ADR-009: Hash-chain audit

**Status:** Accepted. Tables, writer, and verifier present. The verifier does
not yet anchor to the genesis value or compare with `audit_heads`.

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
  separate append-only sink.

## ADR-010: No DC/USD market

**Status:** Accepted. Design.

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

**Status:** Accepted. Organization profile, simulated flags, and frontend
labels are partial; end-to-end isolation is not verified.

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

## Related documents

- [Architecture](../architecture/ARCHITECTURE.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Governance](../governance/GOVERNANCE.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Development](DEVELOPMENT.md)
