# Known Limitations

This document lists limitations that are visible from the design and the
current source tree. It does not contain test results. The implementation owner
must update it after running builds, tests, sanitizers, dependency scans, and
reviews.

If `IMPLEMENTATION_STATUS.md` exists, it supersedes this file for build and test
state. Do not treat an empty result table as a pass.

## 1. Verification status

| Check | Result | Evidence |
|---|---|---|
| Debug build | Not recorded; CI workflow defined | None |
| Release build | Not recorded | None |
| Unit tests | Not recorded; test sources absent | None |
| Integration tests | Not recorded; test sources absent | None |
| ASan | Not recorded; CI job defined | None |
| UBSan | Not recorded; CI job defined | None |
| TSan | Not configured | None |
| Static analysis | Not recorded; clang-tidy job defined | None |
| Dependency scan | Not recorded; JS audit and partial SBOM jobs defined | None |
| Backup restore | Not recorded; scripts present | None |
| Authorization matrix | Not recorded | None |
| Load test | Not recorded | None |
| Independent security review | Not performed | None |
| Privacy review | Not performed | None |
| Legal review | Not performed | None |
| Tax review | Not performed | None |

"Not recorded" means unknown, not passing. A CI workflow definition is not a
result. Do not publish a claim that a check passed without a dated record
naming the commit, environment, command, and reviewer.

## 2. Implementation gaps

At the time of writing, the source tree does not contain:

- HTTP routes beyond `GET /api/v1/health`;
- login, logout, or account-management routes;
- governance proposal, vote, and execution routes;
- marketplace persistence, escrow orchestration, or trading routes;
- bounty, asset, auction, index, or disclosure workflows;
- index observation ingestion or snapshot generation;
- tests or a `tests/` directory;
- recorded build, test, sanitizer, dependency-scan, load, or restore results;
- audit head anchoring in the verifier;
- rate limiting;
- independent security, privacy, legal, or tax review.

Domain and service code exists for money, ledger posting, voting, valuation,
matching, index math, audit, sessions, and crypto helpers. Presence is not
evidence of correctness or reachability.

## 3. Structural limitations

### 3.1 IE11 is retired

Microsoft ended IE11 support in June 2022. The baseline remains for old school
hardware, but IE11 receives no security updates. It constrains:

- JavaScript APIs and syntax;
- cookie behavior and CSRF design;
- CSP and security header options;
- accessibility and testing;
- frontend performance.

Mitigation: isolate old machines, keep the UI small, plan a modern baseline,
and do not expose IE11 clients to the public internet without controls. This is
a known limitation, not a recommendation to keep IE11.

### 3.2 Synchronous database access

The current services use synchronous PostgreSQL calls (`execSqlSync`). Each
request occupies a thread while waiting on the database. Throughput and
denial-of-service resilience are limited. Keep transactions short, use a
bounded connection pool, and measure before scaling. An asynchronous design is
future work.

### 3.3 Single PostgreSQL primary

The reference topology has one primary and no automatic failover. A database
outage stops the service. Recovery depends on backups and restore procedures.
High availability is not implemented.

### 3.4 Per-market serialization

Matching locks a market to protect the book and settlement. This is correct but
limits throughput per market and can cause contention during peaks. It is
acceptable for club scale and not for a high-frequency exchange.

### 3.5 Hash chain is tamper-evident only

A database operator with sufficient access can rewrite audit events and
recompute the chain. The chain detects edits only when verified against a
trusted head. External anchoring, a separate append-only log, or notarization
is not implemented.

The current verifier also starts from the first stored event rather than
proving the chain against the genesis value, does not compare the final hash
with `audit_heads`, and checks only a bounded number of events per call. Those
gaps mean a partial rewrite or truncation may not be detected by the current
verifier.

### 3.6 No DC/USD market or conversion

There is no cash deposit, redemption, or DC/USD pair. DCPI is an indirect
indicator and can be stale. Members cannot convert DC to USD through the
system. This is a deliberate legal and economic design choice, not a missing
feature to be added casually.

### 3.7 Thin-market index quality

DCPI can be noisy, stale, or influenced in a small market. Minimum trade,
category, and member counts reduce but do not eliminate manipulation. The index
is not a price at which anyone must trade.

### 3.8 Asset valuation is subjective

Fair market value depends on comparables, condition, and judgment. A haircut
reduces but does not eliminate overvaluation. A recorded value is not a
guarantee that the asset can be sold for that amount.

The current acquisition helper computes the offer with a single division and
rounds down, which matches policy. Its header comment says "rounds half up";
the comment is wrong and should be corrected so it does not invite a behavior
change.

### 3.9 Distribution metrics on small samples

Gini and HHI are sensitive to small member counts and zero balances. They
describe a snapshot and can mislead. They are not disciplinary or ranking
tools.

### 3.10 Governance collusion

Quorum, evaluator requirements, and public records reduce insider risk but do
not prevent coordinated DMC members from approving a harmful proposal. External
audit, rotation, and member oversight are necessary.

### 3.11 Session lookup per request

Opaque server sessions require a database lookup per request. This is simple
and revocable, but it adds load and a dependency on database availability.
Caching sessions would introduce revocation complexity and is not part of the
first version.

### 3.12 C++ memory safety

C++ requires manual attention to lifetimes, bounds, and integer overflow.
Sanitizers, static analysis, code review, and tests are required. The current
tree contains parsers, money arithmetic, SQL access, and cryptography helpers,
so the risk is present, not theoretical. No sanitizer result is recorded.

### 3.13 No file uploads

The first version does not accept uploads. Evidence for asset valuation,
bounty submissions with attachments, and dispute documents must be handled
through a separate, reviewed process. Do not add uploads without a security
review.

### 3.14 Migration runner limitations

A migration runner exists in `dcms-server --migrate` and in `dcms.ps1`. It
applies each file once in lexical order, each inside its own transaction, and
records the filename in `schema_migrations`. It does not support down
migrations, checksums, or a dry run. If a migration does not record itself, it
may run again. A failed migration leaves the transaction rolled back, but
manual recovery may still be needed.

### 3.15 Platform coverage

The presets assume MSYS2 UCRT64 at `C:/msys64/ucrt64`. CI defines Linux GCC and
Windows MSYS2 jobs, but no CI result is recorded in this repository. macOS is
not covered. The helper is PowerShell and Windows-oriented; the `dcms` shell
entry point and scripts provide a POSIX path but are unverified here.

### 3.16 Unpinned build-time fetch

CMake can fetch Drogon v1.9.9 and GoogleTest v1.14.0 at configure time. Tags
are pinned, but the fetch is a network and supply-chain dependency. A release
build should use pinned artifacts with recorded hashes. The Drogon submodule
fetch is a separate dependency.

### 3.17 Schema is a draft

The initial migration is a design draft. It may change before the first
release. Do not treat table names or columns as a stable public API.

### 3.18 No certification or independent review

DCMS targets OWASP ASVS 5.0 Level 2 as a design goal. It is not certified,
audited, or independently reviewed. No legal, privacy, or tax review has been
completed. See [SECURITY.md](../../SECURITY.md) and
[LEGAL_SAFEGUARDS.md](../compliance/LEGAL_SAFEGUARDS.md).

### 3.19 Operational maturity

Backups, restore drills, monitoring, alerting, incident response, and patching
are design requirements, not proven operations. A deployment without them is
not ready for real data.

### 3.20 Frontend and accessibility

The frontend source and ES5 build output are present, but the interface has not
been verified end to end. IE11 compatibility increases testing burden.
Accessibility has not been audited. Do not claim WCAG conformance.

### 3.21 HTTP API surface

Only `GET /api/v1/health` is registered in `apps/server/main.cpp`. Domain and
service code is not reachable through the API. Do not describe a workflow as
available because its domain function exists. A separate `docs/API.md` route
draft exists; it is a proposal, not evidence that the routes are registered.

### 3.22 Voting threshold conversion

The vote evaluator compares a truncated basis-point ratio with a stored
threshold. With the default `6667`, a 2-of-3 vote yields 6666 and fails, even
though policy defines two thirds as passing. See
[GOVERNANCE.md](../governance/GOVERNANCE.md). This must be fixed or the policy
must explicitly adopt truncation.

### 3.23 Evaluator seat enforcement

The vote evaluator checks that every existing evaluator approves a
constitutional change, but it does not require that two evaluator seats exist.
A constitutional proposal could pass with vacant evaluator seats if the quorum
configuration permits it. Policy requires both seats to be filled and approve.

### 3.24 No rate limiting

No application-level rate limiting is implemented. The health route is the only
current route, but login and write routes will need limits before exposure.
Proxy-level limits are an operational control, not part of this tree.

### 3.25 Test coverage is absent

There are no test sources and no recorded test results. The CI workflows are
definitions. Core invariants such as ledger balance, idempotency, matching
concurrency, organization isolation, and audit tamper detection are not
demonstrated by a test in this repository.

Because `dcms-tests` is created from an empty glob, a CMake configure with
`DCMS_BUILD_TESTS=ON` may fail before any test exists. `.\dcms.ps1 setup` and
`.\dcms.ps1 configure` use that default. Configure with
`-DDCMS_BUILD_TESTS=OFF` for a server-only build, or add tests.

## 4. What this document is not

This is not a risk acceptance record. The deployment owner must decide which
limitations are acceptable for a specific use, document the decision, and
obtain the required reviews. A limitation listed here is not automatically
approved.

## Related documents

- [Next steps](NEXT_STEPS.md)
- [Development](DEVELOPMENT.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Security policy](../../SECURITY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
