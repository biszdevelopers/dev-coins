# Next Steps

This document is a work queue for the implementation owner. It is not a
roadmap promise. Items are listed because the design, the verified baseline, or
the remaining limitations imply them, not because they are funded, staffed, or
scheduled.

The baseline in section 1 was executed on 2026-12-01. Update this file after a
build, test, sanitizer run, dependency scan, or review. Record the commit,
environment, command, result, and reviewer. Do not mark an item complete
without evidence.

Related documents:

- [Known limitations](KNOWN_LIMITATIONS.md)
- [Test results](../../TEST_RESULTS.md)
- [Implementation status](../../IMPLEMENTATION_STATUS.md)
- [Security status](../../SECURITY_STATUS.md)
- [Development](DEVELOPMENT.md)
- [Architecture](../architecture/ARCHITECTURE.md)

## 1. Verified baseline

Completed on 2026-12-09 against the current tree:

- [x] Configured and built the `dev` preset on Windows 11 with GCC 16.2.0 and
      CMake/Ninja (MSYS2 UCRT64).
- [x] Started `dcms-server` against PostgreSQL and confirmed health plus the
      full controller set.
- [x] Applied migrations `001` through `032` to a fresh development database.
- [x] Ran 357 GoogleTest registrations, including 181 unit and security cases
      and the 175-case domain harness.
- [x] Ran `scripts/smoke-test.py`: 23/23 passed.
- [x] Ran `scripts/extended-test.py`: 12/12 passed.
- [x] Ran the subsystem suites: Archive 8/8, Build Lab 10/10 and 8/8
      authoring, AI subsidy 10/10, lifecycle 8/8, Atlas 10/10 and 7/7
      authoring, evidence 11/11, governance 5/5, treasury 11/11, printing 7/7,
      sanctions 5/5, community objectives 4/4, profiles 6/6, abuse review 4/4,
      content proposals 4/4, services 4/4, evidence retention 4/4.
- [x] Ran Playwright in headless Chromium at desktop and 375px: 7/7 passed,
      including the axe-core scans.
- [x] Ran the ES5 parse and forbidden-runtime scan.
- [x] Ran `dcms-sim --self-test`: 10/10 scenarios, deterministic same-seed
      reports.
- [x] Confirmed zero unbalanced ledger transactions and zero wallet-cache
      mismatches after the live API flows.

Exact commands and environment details are in [TEST_RESULTS.md](../../TEST_RESULTS.md).

## 2. Remaining engineering sequence

The order below respects dependencies. It is a suggestion, not a commitment.

### 2.1 Security verification

- [x] Run TSan under WSL and record the result; the CI job is defined for
      Linux.
- [ ] Commission an independent security review and penetration test.
- [ ] Review the threat model with an independent reviewer.
- [x] Sign periodic audit snapshots and verify the signature.
- [x] Decide the row-level-security position (application-enforced scope;
      recorded residual).
- [x] Add an operator-configured malware scanner adapter and keep unscanned
      files quarantined.
- [x] Add the global request limiter and keep login throttling.

### 2.2 Production deployment

- [x] Publish native Linux (`tar.gz`) and Windows (`zip`) release artifacts with
      SHA-256 checksums and runtime manifest or bundled DLLs.
- [x] Document the server runbook: PostgreSQL 18, SQLite 3, owner/runtime/backup
      roles, migrations, Linux systemd and Windows service setup, TLS, upgrades,
      rollback, backups, and verification.
- [ ] Deploy behind a TLS reverse proxy and verify headers, cookies, and
      redirects; the runbook and a readiness sample are in
      [Server deployment](../DEPLOYMENT.md) and
      [deployment readiness](../operations/DEPLOYMENT_READINESS.md).
- [ ] Decide whether login throttling must survive restart and scale across
      processes; if yes, move it to a shared store.
- [x] Execute a backup and restore drill against a restored database and start a
      second server against it.
- [ ] Add monitoring, alerting, structured logging with redaction, and an
      incident response runbook.
- [x] Decide on high availability and failover (single primary accepted for club
      scale).
- [x] Define evidence retention, holds, reference counting, and physical
      deletion.

### 2.3 Content and service completeness

- [x] Add a member-initiated content proposal form that feeds the bounty
      marketplace.
- [ ] Add community-run seasonal events beyond the verified objective sources.
- [ ] Integrate a vendor-specific print or carrier API when a vendor is selected;
      CSV export, carrier, and tracking fields are implemented.
- [ ] Add dedicated moderation for profile pictures if the evidence review is
      not sufficient.
- [ ] Extend abuse detection beyond duplicate evidence, circular transfers, and
      rapid card resales if the audit review proves insufficient.

### 2.4 Data protection

- [ ] Complete privacy and data protection review for the intended deployment.
- [x] Define and test evidence retention and deletion execution.
- [ ] Confirm student-data approvals, parent notice, and consent requirements
      for classroom use.
- [ ] Review logs and exports for personal data and set retention limits.
- [ ] Review profile publication, picture evidence, and mastery records with the
      privacy owner.

### 2.5 Compatibility

- [x] Decide that IE11 is not a runtime target and keep the ES5 guard.
- [ ] If IE11 becomes required, run a real runtime test and document the result.
- [x] Run the automated axe-core accessibility scan and fix findings.
- [ ] Run a manual assistive-technology review.

### 2.6 Test depth

- [x] Add `tests/integration` with database-level constraint and trigger tests.
- [ ] Expand the authorization matrix to every role and resource.
- [ ] Add golden tamper-detection tests for the audit verifier, including
      truncation and head mismatch.
- [x] Add and run a measured authenticated load test.
- [x] Add restore verification to the test record.

### 2.7 Documentation

- [ ] Keep [API.md](../API.md) and `docs/api/openapi.yaml` aligned with the
      controllers; the Markdown API is current, the OpenAPI file lags newer
      subsystems.
- [x] Build the separate VitePress site under `docs-site` and link it to the
      canonical Markdown files.
- [x] Add a changelog entry for user-visible changes.
- [ ] Replace all placeholder contacts before deployment.
- [ ] Re-run the documentation link and ASCII checks after edits.

## 3. Verification gates

| Gate | Command or method | Result | Date | Reviewer |
|---|---|---|---|---|
| Debug build | `cmake --build --preset dev` | Passed | 2026-12-09 | Automated |
| Release build | `.github/workflows/release.yml` | Passed; `v0.3.0` Linux `tar.gz` and Windows `zip` published | 2026-12-18 | Automated |
| GitHub Actions release | `.github/workflows/release.yml` | Both platform artifacts, both migration engines, bundled Windows DLLs, and checksum files verified | 2026-12-18 | Automated |
| Unit tests | `ctest --preset dev` | 357 registrations passed | 2026-12-09 | Automated |
| Domain harness | `dcms-domain-tests.exe` | 175 cases passed | 2026-12-09 | Automated |
| API smoke | `python scripts/smoke-test.py` | 23/23 passed | 2026-12-09 | Automated |
| Extended integration | `python scripts/extended-test.py` | 12/12 passed | 2026-12-09 | Automated |
| Archive and XP | `python scripts/archive-test.py` | 8/8 passed | 2026-12-09 | Automated |
| Build Lab | `python scripts/buildlab-test.py` | 10/10 passed | 2026-12-09 | Automated |
| Build Lab authoring | `python scripts/buildlab-authoring-test.py` | 8/8 passed | 2026-12-09 | Automated |
| AI subsidy | `python scripts/ai-subsidy-test.py` | 10/10 passed | 2026-12-09 | Automated |
| Member lifecycle | `python scripts/member-lifecycle-test.py` | 8/8 passed | 2026-12-09 | Automated |
| Atlas | `python scripts/atlas-test.py` | 10/10 passed | 2026-12-09 | Automated |
| Atlas authoring | `python scripts/atlas-authoring-test.py` | 7/7 passed | 2026-12-09 | Automated |
| Evidence | `python scripts/evidence-test.py` | 11/11 passed | 2026-12-09 | Automated |
| Governance timers | `python scripts/governance-timers-test.py` | 5/5 passed | 2026-12-09 | Automated |
| Treasury | `python scripts/treasury-test.py` | 11/11 passed | 2026-12-09 | Automated |
| Printing | `python scripts/printing-test.py` | 7/7 passed | 2026-12-09 | Automated |
| Sanctions | `python scripts/sanctions-test.py` | 5/5 passed | 2026-12-09 | Automated |
| Community objectives | `python scripts/community-objectives-test.py` | 4/4 passed | 2026-12-09 | Automated |
| Profiles and mastery | `python scripts/profiles-test.py` | 6/6 passed | 2026-12-09 | Automated |
| Abuse review | `python scripts/abuse-flags-test.py` | 4/4 passed | 2026-12-09 | Automated |
| Content proposals | `python scripts/content-proposals-test.py` | 4/4 passed | 2026-12-10 | Automated |
| Service marketplace | `python scripts/services-test.py` | 4/4 passed | 2026-12-10 | Automated |
| Asset lifecycle | `python scripts/asset-lifecycle-test.py` | 5/5 passed | 2026-12-10 | Automated |
| Sanction penalties | `python scripts/penalties-test.py` | 3/3 passed | 2026-12-10 | Automated |
| Deadline suspensions | `python scripts/deadline-suspensions-test.py` | 2/2 passed | 2026-12-10 | Automated |
| Bounty defences | `python scripts/defence-test.py` | 4/4 passed | 2026-12-10 | Automated |
| Verification records | `python scripts/verification-test.py` | 2/2 passed | 2026-12-10 | Automated |
| Evidence retention and scanner | `python scripts/evidence-retention-test.py` | 4/4 passed | 2026-12-09 | Automated |
| Database integrity | `python tests/integration/db_integrity_test.py` | 7/7 passed | 2026-12-09 | Automated |
| Accessibility | axe-core via Playwright, light and dark | Passed | 2026-12-10 | Automated |
| Load test | `python scripts/load-test.py --requests 200 --concurrency 8` | 0 errors; p95 24.92 ms | 2026-12-09 | Automated |
| Restore drill | `python scripts/restore-drill.py` | Passed with second server | 2026-12-09 | Automated |
| Browser tests | `pnpm test:browser` | 5/5 passed | 2026-12-09 | Automated |
| ES5 guard | `pnpm check:es5` | Passed | 2026-12-09 | Automated |
| Simulator | `dcms-sim --self-test` | 10/10 passed | 2026-12-09 | Automated |
| Ledger reconciliation | Supply report after live flows | 0/0 | 2026-12-09 | Automated |
| ASan | CI sanitizer job | Passed | 2026-12-09 | CI |
| UBSan | CI sanitizer job | Passed | 2026-12-09 | CI |
| TSan | WSL TSan build of `dcms-tests` and `dcms-domain-tests` | 181 + 175 passed | 2026-12-10 | Automated |
| Static analysis | CI clang-tidy job | Passed | 2026-12-09 | CI |
| Dependency scan | CI audit, license, SBOM | Passed for JavaScript; C++ scan absent | 2026-12-09 | CI |
| Authorization matrix | Test suite | Partial | 2026-12-09 | Automated |
| Backup restore | Restore drill plus second server | Passed | 2026-12-09 | Automated |
| Load test | 200 authenticated reads, concurrency 8 | 744 req/s; p95 24.92 ms; 0 errors | 2026-12-09 | Automated |
| Threat model review | Review record | Not run | | |
| Independent security review | External report | Not run | | |
| Privacy review | Written review | Not run | | |
| Legal review | Written opinion | Not run | | |
| Tax review | Written analysis | Not run | | |

An empty cell means not done. Do not replace an empty cell with "pass" without
evidence.

## 4. Documentation updates

- [x] Added `IMPLEMENTATION_STATUS.md`, `TEST_RESULTS.md`, and
      `SECURITY_STATUS.md` at the repository root.
- [x] Updated `KNOWN_LIMITATIONS.md` after the verified baseline.
- [x] Updated `DEVELOPMENT.md` with the tested commands and tool versions.
- [x] Updated `ARCHITECTURE.md` for the implemented controller set, ledger,
      matching, audit verification, and remaining deployment gaps.
- [x] Updated `THREAT_MODEL.md` control status and residual risks.
- [x] Updated `GOVERNANCE.md` for the 6666-bps two-thirds threshold and the
      implemented closure model.
- [x] Updated `CLASSROOM_MODE.md` for the classroom CLI.
- [x] Updated `PRIVACY.md` and `DATA_PROTECTION.md` for profile publication and
      mastery records.
- [x] Updated `ECONOMIC_MODEL.md` when a formula, window, or threshold changes.
- [x] Updated `GOVERNANCE.md` when a role or threshold changes.
- [x] Add a changelog entry for user-visible changes.
- [ ] Keep `docs/api/openapi.yaml` aligned with the Markdown API.
- [ ] Replace all placeholder contacts before deployment.

## 5. Open decisions

These need a named owner and a recorded decision:

- [ ] Production PostgreSQL major version and hosting model.
- [ ] Whether IE11 remains a required baseline after the first deployment.
- [ ] Whether MFA is required for all privileged roles or only administrators.
- [ ] Session idle and absolute timeout values.
- [x] Password reset and account recovery process (administrator-issued
      single-use codes; see [MEMBER_LIFECYCLE.md](../MEMBER_LIFECYCLE.md)).
- [ ] Whether email is used at all, and through which processor.
- [ ] Bounty reward delegation limits within an envelope.
- [ ] Asset valuation evidence retention and format.
- [ ] Auction reserve and minimum increment policy; automatic close exists.
- [ ] Index basket composition and rebalancing schedule.
- [ ] Data retention values confirmed by counsel.
- [ ] Whether a mainland-China deployment is in scope.
- [ ] Release signing and artifact distribution.
- [ ] Incident response owner and contact tree.
- [ ] Whether login throttling must be durable and shared across processes.

## 6. Release readiness

A production-ready release is not ready until:

- [x] Builds and unit, API, browser, and simulator tests pass on the supported
      toolchain, with results recorded.
- [x] Release build is recorded and tagged Linux and Windows artifacts are published.
- [x] Sanitizer and static-analysis results are recorded in the Security
      workflow; independent review is still required.
- [ ] Dependency vulnerabilities are triaged.
- [x] Authorization and organization isolation tests pass for the covered
      paths.
- [x] Ledger invariants and audit chain verification pass for the covered
      paths.
- [x] Backup restore has been tested against a restored database and a second
      server instance.
- [x] Threat model exists and reflects the implementation.
- [ ] Threat model has been independently reviewed.
- [ ] Privacy notice and data protection review are complete.
- [ ] Legal, tax, and education reviews are complete for the intended use.
- [ ] Placeholder contacts are replaced.
- [ ] Known limitations are accepted in writing by the deployment owner.
- [ ] An independent security review or penetration test is complete.
- [x] Server deployment runbook covers PostgreSQL, systemd, TLS, upgrades,
      rollback, and backups.
- [ ] TLS and production deployment have been exercised on the operator host.
- [ ] No claim of certification or approval is made without evidence.

## Related documents

- [Known limitations](KNOWN_LIMITATIONS.md)
- [Development](DEVELOPMENT.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Test results](../../TEST_RESULTS.md)
- [Security policy](../../SECURITY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
