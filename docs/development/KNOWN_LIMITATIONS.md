# Known Limitations

This document lists limitations that remain after the verified baseline of
2026-12-18. Test results, commands, and environment details are in
[TEST_RESULTS.md](../../TEST_RESULTS.md). Phase-level status is in
[IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md). Security posture is
in [SECURITY_STATUS.md](../../SECURITY_STATUS.md).

Status labels: implemented, tested, partially tested, not tested, and deferred.
A limitation is not automatically accepted risk. The deployment owner must
decide which limitations are acceptable for a specific use and record the
decision.

## 1. Verification status

| Check | Result | Evidence |
|---|---|---|
| Debug build | Passed 2026-12-09 | GCC 16.2.0, CMake/Ninja, MSYS2 UCRT64 |
| Release build | Passed 2026-12-19; published as `v0.4.1` | GitHub Actions Release workflow; Linux `tar.gz` and Windows `zip` checksums verified |
| Database backends | PostgreSQL 18 and SQLite 3 | CTest 357/357; SQLite smoke/feature and subsystem suites; PostgreSQL smoke 23/23; restore and transfer drills |
| Admin control plane | Implemented and tested | Overview, Features, Members, Settings, Audit tabs, 22 module flags, maintenance mode, MFA step-up, audit records |
| Unit and security tests | Passed 181 cases | `dcms-tests`; see TEST_RESULTS.md |
| Domain test harness | Passed 175 cases | `dcms-domain-tests`; subset of the domain tests |
| API smoke suite | Passed 23/23 | `scripts/smoke-test.py` |
| Extended integration suite | Passed 12/12 | `scripts/extended-test.py` |
| XP, Archive, and card market | Passed 8/8 | `scripts/archive-test.py` |
| Build Lab engine and API | Passed 10/10 | `scripts/buildlab-test.py` |
| Build Lab authoring | Passed 8/8 | `scripts/buildlab-authoring-test.py` |
| AI subsidy | Passed 10/10 | `scripts/ai-subsidy-test.py` |
| Member lifecycle | Passed 8/8 | `scripts/member-lifecycle-test.py` |
| Atlas campaign and challenges | Passed 10/10 | `scripts/atlas-test.py` |
| Atlas authoring | Passed 7/7 | `scripts/atlas-authoring-test.py` |
| Community objectives | Passed 4/4 | `scripts/community-objectives-test.py` |
| Profiles and mastery | Passed 6/6 | `scripts/profiles-test.py` |
| Abuse review | Passed 4/4 | `scripts/abuse-flags-test.py` |
| Content proposals | Passed 4/4 | `scripts/content-proposals-test.py` |
| Evidence retention and scanner | Passed 4/4 | `scripts/evidence-retention-test.py` |
| Database integrity | Passed 7/7 | `tests/integration/db_integrity_test.py` |
| Accessibility scans | Passed in light and dark themes | axe-core via Playwright |
| Authenticated load | 0 errors; p95 24.92 ms | 200 reads at concurrency 8 |
| Live restore drill | Passed | restored database plus second server |
| Service marketplace | Passed 4/4 | `scripts/services-test.py` |
| Asset lifecycle | Passed 5/5 | `scripts/asset-lifecycle-test.py` |
| Sanction penalties | Passed 3/3 | `scripts/penalties-test.py` |
| Deadline suspensions | Passed 2/2 | `scripts/deadline-suspensions-test.py` |
| Bounty defences | Passed 4/4 | `scripts/defence-test.py` |
| Verification records | Passed 2/2 | `scripts/verification-test.py` |
| Governance timer suite | Passed 5/5 | `scripts/governance-timers-test.py` |
| Evidence uploads and review | Passed 11/11 | `scripts/evidence-test.py` |
| Treasury procurement and shop | Passed 11/11 | `scripts/treasury-test.py` |
| Print editions and fulfillment | Passed 7/7 | `scripts/printing-test.py` |
| Sanctions | Passed 5/5 | `scripts/sanctions-test.py` |
| Browser tests | Passed 13/13 | Playwright, headless Chromium, light/dark pages/tabs, desktop, 375px and 320px |
| ES5 parse and forbidden-API scan | Passed | `pnpm build`, `pnpm check:es5` |
| Simulator self-test | Passed 10/10 | `dcms-sim --self-test`; deterministic same-seed reports |
| Ledger reconciliation | 0 unbalanced, 0 wallet-cache mismatches | Supply report after live flows |
| ASan and UBSan | Passed in CI (GCC and Clang) | Linux GitHub Actions run 46663221293 |
| TSan | Passed on WSL Ubuntu (181 unit + 175 domain tests) | `build/tsan-linux`; logs in `.local/tsan-*.log` |
| Static analysis | Passed in CI | clang-tidy on the Linux build |
| Dependency scan | JavaScript audit and SBOM pass in CI; C++ scan absent | Security workflow |
| Backup restore | Passed with restored database and second server | `scripts/restore-drill.py` |
| Authorization matrix | Partially tested | Smoke covers IDOR, cross-organization access, and privilege escalation |
| Load test | Passed on the local authenticated path | 200 reads, concurrency 8, 0 errors; p95 24.92 ms |
| IE11 runtime | Not tested | Bundle is ES5-parse verified; IE11 is retired |
| Independent security review | Not performed | None |
| Penetration test | Not performed | None |
| Privacy review | Not performed | None |
| Legal review | Not performed | None |
| Tax review | Not performed | None |

A CI workflow definition is not a result. Do not publish a claim that a check
passed without a dated record naming the commit, environment, command, and
reviewer.

## 2. Remaining operational and external gates

The software now implements the previously listed content proposals, evidence
scanner adapter, retention collection, print-batch export and carrier fields,
database-level integration tests, accessibility scan, and live restore drill.
The remaining items are operational or external:

- database row-level security is an accepted residual risk; organization scope
  is application-enforced (ADR-014);
- no malware scanner is installed in this environment; the adapter and
  quarantine fallback exist, and unscanned files stay restricted (ADR-015);
- high availability and multi-region failover are not deployed; a single
  primary is accepted for club scale (ADR-013);
- external calibration of the index against market data;
- community-run seasonal events outside the verified objective sources;
- external moderation of profile pictures beyond the evidence review process;
- abuse detection coverage beyond duplicate evidence, circular transfers, rapid
  card resales, and circular card trades; the remaining categories rely on audit
  review;
- a vendor-specific print or carrier API; the CSV export and tracking fields are
  implemented (ADR-016);
- IE11 runtime behavior; IE11 is not a supported runtime target (ADR-012);
  legacy UUID-keyed PostgreSQL databases require `scripts/transfer-db.py` into
  a freshly migrated PostgreSQL or SQLite database before switching to the
  integer-keyed schema (legacy audit snapshots are not re-signed); SQLite
  serializes writers to one node.
- a manual assistive-technology review beyond the automated axe-core scan;
- TSan has a Linux CI job and a WSL result (181 unit and 175 domain tests);
  Windows TSan is not a target;
- independent security, privacy, legal, or tax review (ADR-017);
- a live TLS and production deployment on a specific operator server. The
  release artifact and the [Server deployment](../DEPLOYMENT.md) runbook are
  available; this repository has not exercised a production deployment.

Implemented workflows are listed in [IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md).
Presence of code is not evidence that every role or failure mode is covered.

## 3. Structural limitations

### 3.1 IE11 is retired

Microsoft ended IE11 support in June 2022. The baseline remains for old school
hardware, but IE11 receives no security updates. It constrains:

- JavaScript APIs and syntax;
- cookie behavior and CSRF design;
- CSP and security header options;
- accessibility and testing;
- frontend performance.

The ES5 bundle parses cleanly and the browser tests pass in Chromium, but IE11
itself was not available for a runtime test. Mitigation: isolate old machines,
keep the UI small, plan a modern baseline, and do not expose IE11 clients to
the public internet without controls.

### 3.2 Synchronous database access

The services use synchronous PostgreSQL calls (`execSqlSync`). Each request
occupies a thread while waiting on the database. Throughput and
denial-of-service resilience are limited. Keep transactions short, use a
bounded connection pool, and measure before scaling. An asynchronous design is
future work. A local authenticated load measurement is recorded; it is not a
production capacity claim.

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
recompute the chain. The verifier walks from genesis, checks sequence
continuity, and compares the head hash, but it cannot prove that the head is
trusted. Signed periodic snapshots (section 3.24) reduce the window, but there
is no independent notarization.

Verification advances an in-process cursor in bounded slices: `/audit/verify`
checks at most 200 events per call. `valid` is only true when `chain_complete`
is true and the head hash matches; larger chains need repeated calls using
`checked_through_seq`. A process restart restarts verification from genesis.

### 3.6 No DC/USD market or conversion

There is no cash deposit, redemption, or DC/USD pair. DCPI is an indirect
indicator and can be stale. Members cannot convert DC to USD through the
system. This is a deliberate legal and economic design choice, not a missing
feature to be added casually.

### 3.7 Thin-market index quality

DCPI can be noisy, stale, or influenced in a small market. Minimum trade,
category, and member counts reduce but do not eliminate manipulation. The index
is not a price at which anyone must trade. The index has not been calibrated
against an external market.

### 3.8 Asset valuation is subjective

Fair market value depends on comparables, condition, and judgment. A haircut
reduces but does not eliminate overvaluation. A recorded value is not a
guarantee that the asset can be sold for that amount.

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
Sanitizers, static analysis, code review, and tests are required. The tree
contains parsers, money arithmetic, SQL access, and cryptography helpers, so
the risk is present, not theoretical. ASan/UBSan and clang-tidy pass on Linux
in CI; ThreadSanitizer and Windows-local sanitizer runs are not recorded.

### 3.13 Evidence storage and scanning

Evidence is accepted through chunked uploads, stored outside PostgreSQL by
SHA-256, and held in quarantine until an administrator or auditor reviews it.
An operator can configure `DCMS_EVIDENCE_SCANNER` or run
`dcms-server --scan-evidence <command>`; without a configured scanner the
records remain `NOT_SCANNED`. There is no preview generator or transcoding
pipeline. The default per-file limit is 20 MB and the final hash step reads the
assembled file into memory. Do not treat verification as a malware guarantee
without a real scanner result.

### 3.14 Migration runner limitations

A migration runner exists in `dcms-server --migrate`, exposed as `make migrate`. It
takes an advisory lock, applies each file once in lexical order, each inside its
own transaction, and records the filename plus a SHA-256 checksum in
`schema_migrations`. A changed checksum for an applied migration is refused, so
editing history requires a new migration. It does not support down migrations or
a dry run. A failed migration leaves the transaction rolled back, but manual
recovery may still be needed.

### 3.15 Platform coverage

The recorded build and tests ran on Windows 11 with MSYS2 UCRT64 and GCC 16.2.0.
The presets assume dependencies under `C:/msys64/ucrt64`. CI defines Linux GCC
and Windows MSYS2 jobs, but no CI result is recorded in this repository. macOS
is not covered. The PowerShell helper is Windows-oriented; the `dcms` shell
entry point and scripts provide a POSIX path that was not exercised in the
recorded results.

### 3.16 Unpinned build-time fetch

CMake can fetch Drogon v1.9.9 and GoogleTest v1.14.0 at configure time. Tags
are pinned, but the fetch is a network and supply-chain dependency. The GitHub
Actions release job records the Drogon version in `BUILD-INFO.txt`, but the
dependency source is not checksum-locked. A future release build should use
content-addressed dependency artifacts with recorded hashes. The Drogon
submodule fetch is a separate dependency.

### 3.17 Schema is not a stable public API

Generated PostgreSQL and SQLite migrations are applied and tested, but table names and columns
may still change. Do not treat the schema as a stable integration contract for
external tools; use the HTTP API.

### 3.18 No certification or independent review

DCMS targets OWASP ASVS 5.0 Level 2 as a design goal. It is not certified,
audited, or independently reviewed. No legal, privacy, or tax review has been
completed. See [SECURITY.md](../../SECURITY.md),
[SECURITY_STATUS.md](../../SECURITY_STATUS.md), and
[LEGAL_SAFEGUARDS.md](../compliance/LEGAL_SAFEGUARDS.md).

### 3.19 Operational maturity

Backups, restore drills, monitoring, alerting, incident response, and patching
are design requirements, not proven operations. The restore drill has been
exercised against a scratch database; a full production recovery on the
operator's host is still a manual procedure. A deployment without these controls
is not ready for real data.

Release artifacts are checksummed but not digitally signed. The SHA-256 file is
published beside the archive, so a compromised GitHub account could replace both.
Verify the download from a trusted channel, review the tag and commit, and
protect the account that publishes releases. Signed tags or signed artifacts are
not yet part of the pipeline.

### 3.20 Frontend and accessibility

The frontend is tested by Playwright in headless Chromium at desktop width,
375px, and 320px in light and dark modes, including every page and tab, and the
ES5 bundle is parse verified with no flex-gap, CSS Grid, or custom-property
dependencies. IE11 runtime is not a supported target. Axe-core scans cover WCAG
2.0/2.1 A and AA on the login page, member pages, every member tab, and the
admin control plane; this is automated coverage, not a manual
assistive-technology review, so do not claim full WCAG conformance.

### 3.21 Rate limiting is per process

API requests are limited to 600 per minute per peer IP, and login/MFA failures
to 5 per 5 minutes per IP and username. The limiter is in-process: it resets on
server restart and is not shared across multiple processes. There is no
per-account lockout or order-spam quota beyond the global window. Proxy-level
limits are an operational control and are not part of this tree.

### 3.22 Governance worker cadence

The governance worker checks due proposals every 15 seconds. It closes expired
voting windows and executes scheduled issuance or retirement. A stopped worker
delays those actions until the next tick; execution failures roll back and are
retried without a visible failure counter. The default effective date remains
immediate, so a proposal that reaches the threshold can still execute before a
member who has not voted has a chance to participate. Use a notice period for
decisions that need one. Monitor worker ticks and repeated execution failures.

### 3.23 Evaluator seat enforcement

Constitutional categories (`MONETARY_POLICY` and `EXTRAORDINARY`) require two
active evaluator seats and at least two evaluator approvals. A proposal fails
if those seats are vacant, and it does not execute on DMC approval alone. The
vote tally exposes `evaluator_approvals` and `evaluator_seats_sufficient`.

### 3.24 Signed audit snapshots are not notarised

`/audit/snapshots` signs the organisation, sequence, head hash, and timestamp
with Ed25519. The signing key is `DCMS_AUDIT_SIGNING_KEY` when set, otherwise a
key derived from `DCMS_MFA_KEY`. Verification checks the signature, that the
message matches the stored columns, and that the public key matches this
deployment. An optional `DCMS_AUDIT_ANCHOR_FILE` records each snapshot to an
append-only file. Snapshots are not sent to an independent notary or transparency
log, so a host operator who controls both the database and the anchor file can
still hide a rewrite. Export anchors off-host for stronger evidence.

### 3.25 No database row-level security

Organization isolation is enforced in application queries and reinforced by
constraints. Row-level security is not enabled. A defect that omits an
organization filter would not be blocked by the database. The smoke suite
covers representative cross-organization and IDOR paths, not every query.

### 3.26 Test coverage gaps

`tests/integration/db_integrity_test.py` covers database constraints and
trigger behavior, including ledger balance, wallet non-negativity, XP
immutability, evidence hash immutability, duplicate usernames, and wallet-cache
reconciliation. A local load result and a live restore drill are recorded. A TSan
CI job is defined but has no local Windows result; coverage-guided fuzz and a
complete authorization matrix are still absent.

### 3.27 Documentation site is separate

The VitePress documentation site in `docs/.vitepress` is deployed to GitHub Pages
at <https://biszdevelopers.github.io/dev-coins/> by the Documentation workflow.
The Markdown files under `docs/` remain the source of truth. The site is not
versioned with a release.

### 3.28 Invitations and recovery are administrator-mediated

There is no email or SMS delivery. Invitation and recovery codes are returned
once to the administrator and must be handed to the member out of band. Member
verification depends on the administrator confirming identity before issuing a
code. Recovery clears MFA only when the administrator selects that option; it
does not restore a lost authenticator secret. Database and audit access must be
restricted because an administrator who can issue codes can take over an
account.

### 3.29 Large bundle serving on Windows

The Drogon static file handler crashed with a stack overflow when serving a
bundle larger than 200 KiB on this Windows build. The application now serves
`/assets/app.js` through `FrontendController`, which reads the file and returns
it as a normal response. Other static files remain on the Drogon handler. Recheck
this workaround when upgrading Drogon or changing the bundle layout.

## 4. What this document is not

This is not a risk acceptance record. The deployment owner must decide which
limitations are acceptable for a specific use, document the decision, and
obtain the required reviews. A limitation listed here is not automatically
approved.

## Related documents

- [Test results](../../TEST_RESULTS.md)
- [Implementation status](../../IMPLEMENTATION_STATUS.md)
- [Security status](../../SECURITY_STATUS.md)
- [Next steps](NEXT_STEPS.md)
- [Gap closure record](GAP_CLOSURE.md)
- [Development](DEVELOPMENT.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Security policy](../../SECURITY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)

