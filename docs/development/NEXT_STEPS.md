# Next Steps

This document is a work queue for the implementation owner. It is not a
roadmap promise. Items are listed because the design or the current source tree
implies them, not because they are funded, staffed, or scheduled.

Update this file after a build, test, sanitizer run, dependency scan, or review.
Record the commit, environment, command, result, and reviewer. Do not mark an
item complete without evidence.

Related documents:

- [Known limitations](KNOWN_LIMITATIONS.md)
- [Development](DEVELOPMENT.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Threat model](../security/THREAT_MODEL.md)

## 1. First: verify the current tree

- [ ] Run `.\dcms.ps1 setup`, then `.\dcms.ps1 doctor`, and record the output.
- [ ] Configure and build the `dev` preset on the target Windows toolchain.
- [ ] Record compiler, CMake, Drogon, and PostgreSQL versions.
- [ ] Start `dcms-server` and confirm `GET /api/v1/health`.
- [ ] Apply migrations to a disposable PostgreSQL 18 database.
- [ ] Record failures and fixes in this file.

Build result:

```
Commit:
Date:
OS:
Compiler:
CMake:
Command:
Result:
Notes:
```

Migration result:

```
PostgreSQL version:
Database:
Commands:
Result:
Notes:
```

## 2. Engineering sequence

The order below respects dependencies. It is a suggestion, not a commitment.

### 2.1 Test harness

- [ ] Add `tests/unit` and `tests/integration` directories with at least one
      test.
- [ ] Confirm `dcms-tests` builds and CTest discovers tests.
- [ ] Add a test database setup and teardown procedure.
- [ ] Add property tests for Money parse/format and overflow.

### 2.2 Identity and sessions

- [ ] Verify Argon2id password hashing and constant-time verification.
- [ ] Implement login, logout, session creation, expiry, and rotation routes.
- [ ] Verify CSRF token issuance and validation on state-changing routes.
- [ ] Add login rate limiting and uniform errors.
- [ ] Verify authorization guards and organization scope on every route.
- [ ] Add tests for role checks and cross-organization denial.

### 2.3 Ledger

- [ ] Verify posting for transfer, issuance, retirement, escrow hold,
      escrow release, trade, reward, and adjustment.
- [ ] Expose ledger commands through authorized routes.
- [ ] Enforce balanced transactions and non-negative member balances in tests.
- [ ] Add supply and control-account reconciliation.
- [ ] Verify idempotency handling for retryable commands.
- [ ] Add tests for concurrent posts and deadlock avoidance.

### 2.4 Governance

- [ ] Implement proposal creation, editing before vote, publication, and close.
- [ ] Implement vote recording with abstention, recusal, and conflict.
- [ ] Fix the two-thirds comparison so exact 2 of 3 passes.
- [ ] Enforce two filled evaluator seats for constitutional changes.
- [ ] Implement execution lock and single execution.
- [ ] Add routes and tests for the worked examples in
      [GOVERNANCE.md](../governance/GOVERNANCE.md).

### 2.5 Audit

- [ ] Document the current canonical hash input and keep it stable.
- [ ] Verify append with per-organization sequence and hash.
- [ ] Verify `audit_heads` update in the same transaction.
- [ ] Fix verification to anchor at genesis and compare with `audit_heads`.
- [ ] Verify full-chain, not only bounded-prefix, verification.
- [ ] Add golden tests and a tamper-detection test.

### 2.6 Assets, bounties, markets

- [ ] Implement asset acquisition, valuation, haircut, inventory, and
      formula-based issuance workflows and routes.
- [ ] Implement bounty listing, submission, review, revision, and reward grant.
- [ ] Implement market persistence, order placement, cancellation, matching,
      partial fills, self-trade prevention, and holdings escrow.
- [ ] Implement physical-goods escrow and dispute resolution.
- [ ] Add concurrency and invariant tests for each module.

### 2.7 Index and analytics

- [ ] Implement observation ingestion and exclusion reasons.
- [ ] Verify normalized category weights and the lower weighted median.
- [ ] Implement stale detection and snapshot fields.
- [ ] Implement chained Fisher DC-CPI and basket versioning.
- [ ] Implement VWAP, TWAP, spread, depth, velocity, turnover, coverage, Gini,
      and HHI with documented windows.
- [ ] Add tests against the worked examples in
      [ECONOMIC_MODEL.md](../economics/ECONOMIC_MODEL.md).

### 2.8 Frontend

- [ ] Verify the TypeScript 5.9.3 and Rollup IIFE build.
- [ ] Compile to ES5 and verify on the target browser.
- [ ] Wire login, ledger, market, governance, and disclosure pages to routes.
- [ ] Verify `textContent` and CSP; no untrusted HTML.
- [ ] Add accessibility checks and keyboard tests.

### 2.9 Operations

- [ ] Verify the migration runner and its `schema_migrations` records.
- [ ] Run a backup and restore drill with the provided scripts.
- [ ] Add structured logging with redaction.
- [ ] Verify health and readiness checks.
- [ ] Add rate limiting and request size limits at the proxy and application.
- [ ] Add a release build with pinned artifacts and hashes.
- [ ] Verify the `dcms.ps1` helper on a clean machine.

### 2.10 HTTP API

- [ ] Add authenticated route groups for account, ledger, governance, market,
      bounty, asset, index, audit, and disclosure.
- [ ] Apply CSRF, role checks, organization scope, and idempotency per route.
- [ ] Add contract tests for request validation and error responses.
- [ ] Do not expose a route until its authorization and invariant tests exist.

## 3. Verification gates

Fill these in only after running the check.

| Gate | Command or method | Result | Date | Reviewer |
|---|---|---|---|---|
| Debug build | `cmake --build --preset dev` | | | |
| Release build | `cmake --build --preset release` | | | |
| Unit tests | `ctest --preset dev` | | | |
| Integration tests | Disposable PostgreSQL | | | |
| ASan | Sanitizer build | | | |
| UBSan | Sanitizer build | | | |
| TSan | Sanitizer build | | | |
| Static analysis | clang-tidy or equivalent | | | |
| Dependency scan | Scanner output | | | |
| Authorization matrix | Test suite | | | |
| Backup restore | Restore drill | | | |
| Load test | Measured scenario | | | |
| Threat model review | Review record | | | |
| Independent security review | External report | | | |
| Privacy review | Written review | | | |
| Legal review | Written opinion | | | |
| Tax review | Written analysis | | | |

An empty cell means not done. Do not replace an empty cell with "pass" without
evidence.

## 4. Documentation updates

- [ ] Add `IMPLEMENTATION_STATUS.md` with build, test, and review results.
- [ ] Update `KNOWN_LIMITATIONS.md` when a limitation is fixed or a new one is
      found.
- [ ] Update `DEVELOPMENT.md` when commands, tool versions, or presets change.
- [ ] Update `ARCHITECTURE.md` when a module boundary or transaction boundary
      changes.
- [ ] Update `THREAT_MODEL.md` when a trust boundary or data flow changes.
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
- [ ] Password reset and account recovery process.
- [ ] Whether email is used at all, and through which processor.
- [ ] Bounty reward delegation limits within an envelope.
- [ ] Asset valuation evidence format without file uploads.
- [ ] Auction reserve and minimum increment policy.
- [ ] Index basket composition and rebalancing schedule.
- [ ] Data retention values confirmed by counsel.
- [ ] Whether a mainland-China deployment is in scope.
- [ ] Release signing and artifact distribution.
- [ ] Incident response owner and contact tree.

## 6. Release readiness

A release is not ready until:

- [ ] Builds and tests pass on the supported toolchain, with results recorded.
- [ ] Sanitizer and static analysis results are recorded and reviewed.
- [ ] Dependency vulnerabilities are triaged.
- [ ] Authorization and organization isolation tests pass.
- [ ] Ledger invariants and audit chain tests pass.
- [ ] Backup restore has been tested.
- [ ] Threat model has been reviewed.
- [ ] Privacy notice and data protection review are complete.
- [ ] Legal, tax, and education reviews are complete for the intended use.
- [ ] Placeholder contacts are replaced.
- [ ] Known limitations are accepted in writing by the deployment owner.
- [ ] No claim of certification or approval is made without evidence.

## Related documents

- [Known limitations](KNOWN_LIMITATIONS.md)
- [Development](DEVELOPMENT.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Security policy](../../SECURITY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
