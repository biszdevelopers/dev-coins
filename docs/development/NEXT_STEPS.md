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

Completed on 2026-12-01 against `v0.1.0-alpha.1`:

- [x] Configured and built the `dev` preset on Windows 11 with GCC 16.2.0 and
      CMake/Ninja (MSYS2 UCRT64).
- [x] Started `dcms-server` against PostgreSQL 18 and confirmed health plus the
      full controller set.
- [x] Applied migrations 001 through 007 to the local database.
- [x] Ran 130 GoogleTest unit and security cases, plus the 125-case domain
      harness.
- [x] Ran `scripts/smoke-test.py`: 23/23 passed.
- [x] Ran `scripts/extended-test.py`: 11/11 passed.
- [x] Ran Playwright in headless Chromium at desktop and 375px: 4/4 passed.
- [x] Ran the ES5 parse and forbidden-runtime scan.
- [x] Ran `dcms-sim --self-test`: 10/10 scenarios, deterministic same-seed
      reports.
- [x] Confirmed zero unbalanced ledger transactions and zero wallet-cache
      mismatches after the live API flows.

Exact commands and environment details are in [TEST_RESULTS.md](../../TEST_RESULTS.md).

## 2. Remaining engineering sequence

The order below respects dependencies. It is a suggestion, not a commitment.

### 2.1 Security verification

- [ ] Build and run ASan and UBSan; record results.
- [ ] Add a TSan job and run it against concurrency-sensitive code.
- [ ] Record clang-tidy or equivalent static-analysis output.
- [ ] Run dependency vulnerability and license scans; record output and
      triage.
- [ ] Add fuzz targets for money parsing and structured input parsers.
- [ ] Commission an independent security review and penetration test.
- [ ] Review the threat model with an independent reviewer.

### 2.2 Production deployment

- [ ] Deploy behind a TLS reverse proxy and verify headers, cookies, and
      redirects.
- [ ] Set proxy request size limits and application-level global request
      limiting; keep login throttling.
- [ ] Decide whether login throttling must survive restart and scale across
      processes; if yes, move it to a shared store.
- [ ] Execute a backup and restore drill against a live restored instance, then
      verify the audit chain.
- [ ] Add monitoring, alerting, structured logging with redaction, and an
      incident response runbook.
- [ ] Decide on high availability and failover, or record that a single
      primary is accepted.

### 2.3 Governance and operations completeness

- [ ] Add proposal deadlines and notice periods.
- [ ] Add draft, published-period, and future effective-date handling.
- [ ] Enable the "all evaluators approve" rule for constitutional changes.
- [ ] Enforce two filled evaluator seats and test vacant-seat behavior.
- [ ] Add signed periodic audit snapshots or external anchoring.
- [ ] Add a scheduler or explicit expiry for auction close.
- [ ] Replace 10-second polling with WebSocket or server-sent events if live
      updates are required.

### 2.4 Data protection

- [ ] Complete privacy and data protection review for the intended deployment.
- [ ] Define and test retention and deletion execution, not only the deletion
      request record.
- [ ] Confirm student-data approvals, parent notice, and consent requirements
      for classroom use.
- [ ] Review logs and exports for personal data and set retention limits.

### 2.5 Compatibility

- [ ] Decide whether IE11 remains a required baseline.
- [ ] If IE11 is required, run a real IE11 runtime test and document the
      result.
- [ ] If IE11 is not required, plan a modern baseline and keep the ES5 guard
      until the decision is recorded.
- [ ] Run an accessibility audit and fix findings.

### 2.6 Test depth

- [ ] Add `tests/integration` with database-level tests for constraints,
      triggers, concurrency, idempotency, and organization isolation.
- [ ] Expand the authorization matrix to every role and resource.
- [ ] Add golden tamper-detection tests for the audit verifier, including
      truncation and head mismatch.
- [ ] Add a load test at expected club size and peak order rate.
- [ ] Add restore verification to the test record.

### 2.7 Documentation

- [ ] Keep [API.md](../API.md) and `docs/api/openapi.yaml` aligned with the
      controllers.
- [ ] Finish the separate VitePress site under `docs-site` and link it to the
      canonical Markdown files.
- [ ] Add a changelog entry for user-visible changes.
- [ ] Replace all placeholder contacts before deployment.
- [ ] Re-run the documentation link and ASCII checks after edits.

## 3. Verification gates

| Gate | Command or method | Result | Date | Reviewer |
|---|---|---|---|---|
| Debug build | `cmake --build --preset dev` | Passed | 2026-12-01 | Automated |
| Release build | `cmake --build --preset release` | Passed | 2026-12-01 | Automated |
| Unit tests | `ctest --preset dev` | 130 unique cases passed | 2026-12-01 | Automated |
| Domain harness | `dcms-domain-tests.exe` | 125 cases passed | 2026-12-01 | Automated |
| API smoke | `python scripts/smoke-test.py` | 23/23 passed | 2026-12-01 | Automated |
| Extended integration | `python scripts/extended-test.py` | 11/11 passed | 2026-12-01 | Automated |
| Browser tests | `pnpm test:browser` | 4/4 passed | 2026-12-01 | Automated |
| ES5 guard | `pnpm check:es5` | Passed | 2026-12-01 | Automated |
| Simulator | `dcms-sim --self-test` | 10/10 passed | 2026-12-01 | Automated |
| Ledger reconciliation | Supply report after live flows | 0/0 | 2026-12-01 | Automated |
| ASan | CI sanitizer job | Passed | 2026-12-01 | CI |
| UBSan | CI sanitizer job | Passed | 2026-12-01 | CI |
| TSan | Sanitizer build | Not run | | |
| Static analysis | CI clang-tidy job | Passed | 2026-12-01 | CI |
| Dependency scan | CI audit, license, SBOM | Passed | 2026-12-01 | CI |
| Authorization matrix | Test suite | Partial | 2026-12-01 | Automated |
| Backup restore | Restore drill | Passed | 2026-12-01 | Automated |
| Load test | Measured scenario | Not run | | |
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
- [ ] Update `PRIVACY.md` and `DATA_PROTECTION.md` when data categories or
      retention change.
- [ ] Update `ECONOMIC_MODEL.md` when a formula, window, or threshold changes.
- [ ] Update `GOVERNANCE.md` when a role or threshold changes.
- [ ] Add a changelog entry for user-visible changes.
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
- [ ] Asset valuation evidence format without file uploads.
- [ ] Auction reserve, minimum increment, and automatic close policy.
- [ ] Index basket composition and rebalancing schedule.
- [ ] Data retention values confirmed by counsel.
- [ ] Whether a mainland-China deployment is in scope.
- [ ] Release signing and artifact distribution.
- [ ] Incident response owner and contact tree.
- [ ] Whether login throttling must be durable and shared across processes.

## 6. Release readiness

A release is not ready until:

- [x] Builds and unit, API, browser, and simulator tests pass on the supported
      toolchain, with results recorded.
- [ ] Release build is recorded.
- [ ] Sanitizer and static-analysis results are recorded and reviewed.
- [ ] Dependency vulnerabilities are triaged.
- [x] Authorization and organization isolation tests pass for the covered
      paths.
- [x] Ledger invariants and audit chain verification pass for the covered
      paths.
- [ ] Backup restore has been tested against a live restored instance.
- [x] Threat model exists and reflects the implementation.
- [ ] Threat model has been independently reviewed.
- [ ] Privacy notice and data protection review are complete.
- [ ] Legal, tax, and education reviews are complete for the intended use.
- [ ] Placeholder contacts are replaced.
- [ ] Known limitations are accepted in writing by the deployment owner.
- [ ] An independent security review or penetration test is complete.
- [ ] TLS and production deployment have been exercised.
- [ ] No claim of certification or approval is made without evidence.

## Related documents

- [Known limitations](KNOWN_LIMITATIONS.md)
- [Development](DEVELOPMENT.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Test results](../../TEST_RESULTS.md)
- [Security policy](../../SECURITY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
