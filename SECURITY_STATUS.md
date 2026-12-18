# Security Status

As of 2026-12-18. This file records the security controls exercised by the
dated tests, the risks that remain, and the gates before any live operation. It
is not a certification, audit, penetration test, or attestation. The supporting
evidence is in [TEST_RESULTS.md](TEST_RESULTS.md); the design analysis is in
[docs/security/THREAT_MODEL.md](docs/security/THREAT_MODEL.md).

Verification environment: Windows 11, GCC 16.2.0, CMake/Ninja (MSYS2 UCRT64),
PostgreSQL 18, Node 24, pnpm 12.14.0, TypeScript 5.9.3, headless Chromium; plus
GitHub Actions Ubuntu 24.04 with GCC 13 for the Release build, security jobs,
and release publication.

## 1. Verified controls

"Verified" means exercised by a dated suite on or before 2026-12-18. It does not mean
proven for every path, role, or deployment.

| Control | Evidence | Status |
|---|---|---|
| Argon2id password hashing and verification | GoogleTest security and unit cases | Tested |
| TOTP HMAC-SHA256 known vector and adjacent steps | GoogleTest security cases | Tested |
| Opaque session tokens; only token hash stored | Schema and session tests; smoke login/logout | Tested |
| `HttpOnly`, `SameSite=Strict`, `Secure` when configured | Cookie helper; smoke login | Tested |
| CSRF token required on state-changing requests | Smoke suite | Tested |
| Login throttling, 5 failures per 5 minutes per IP and username | Smoke suite returns 429 | Tested |
| Parameterized SQL; SQL injection attempt on login | Smoke suite | Tested for covered endpoints |
| Server-side authorization and IDOR denial | Wallet IDOR and cross-organization smoke checks | Tested |
| Privilege escalation denial | Smoke suite | Tested |
| Organization scoping; duplicate username requires `organization_slug` | Smoke suite; 409 `ORGANIZATION_REQUIRED` path | Tested |
| MFA enrollment, confirmation, login, and disable | Extended suite | Tested |
| Session-bound MFA proof, TOTP single-use, password re-auth for enrollment/disable | Extended suite; migration 007 | Tested |
| Proposal-backed asset acquisition with exact approved amount | Smoke suite | Tested |
| Admin cannot grant DMC, evaluator, or admin roles | Smoke suite | Tested |
| Admin suspension, session revocation, and pseudonymization | Extended suite | Tested |
| Audit-chain verification in bounded slices (genesis to head) | Smoke and extended suites | Tested |
| API and static security headers; production Secure-cookie guard; `__Host-` cookie prefix | Live HTTP assertion; configuration test | Tested |
| Password change and session behavior | Extended suite; fresh TOTP required when MFA is enabled | Tested |
| Stored XSS rendered as plain text; no untrusted HTML | Smoke suite; frontend uses `textContent`; bundle gate bans HTML sinks | Tested |
| Content Security Policy and security headers | Server post-handling advice and static headers | Implemented; not directly asserted by the recorded suites |
| 1 MiB request body limit | Oversized request smoke check | Tested |
| Balanced double-entry ledger; non-negative member wallets | Database triggers, domain tests, live flows | Tested |
| Idempotent transfers and order commands | Smoke and extended suites | Tested |
| Concurrent double-spend prevention | Extended suite race | Tested |
| Self-trade prevention and order escrow | Smoke and extended suites | Tested |
| Audit chain genesis anchor, sequence continuity, head hash | GoogleTest and smoke audit verification; incremental cursor | Tested |
| Governance DMC authorization and MFA gate | Smoke and extended suites | Tested |
| Exact 2-of-3 threshold at 6666 bps; recusal-aware quorum | GoogleTest and smoke issuance | Tested |
| Envelope consumption and retirement | Smoke and extended suites | Tested |
| Privacy export and pseudonymization workflow | Smoke and extended suites | Tested |
| Disclosures and complaints | Smoke suite | Tested |
| Secret scan, license inventory, and partial SBOM | GitHub Actions Security workflow | Executed |
| Backup and restore drill | Scratch database restore with row counts compared | Tested |
| XP and Archive settlement | Unique award indexes, CSPRNG pulls, idempotent commands, archive suite | Tested for core flows |
| Build Lab state and rewards | Server-authoritative JSON state, hidden defect filtering, unique first-completion rewards, Build Lab suite | Tested for core flows |
| AI subsidy settlement | Priced registry, unique usage periods, quality and cost ceilings, envelope funding, AI suite | Tested for core flow |
| AI subsidy appeals | Independent reviewer, original-reviewer exclusion, envelope-funded positive correction, clawback, audit and notification | Tested |
| Invitation registration and recovery | Hashed single-use tokens, expiry, transactional consumption, opening-allocation uniqueness, session revocation, lifecycle suite | Tested |
| Bounty team settlement | Exact basis-point shares, consent gate, per-member grants, milestone uniqueness, envelope accounting, extended suite | Tested for core flow |
| Governance notice and deadlines | Server-enforced voting window, worker closure, scheduled effective dates, treasury-attributed execution, timer suite | Tested |
| Atlas progress and challenges | Per-member chapter keys, verified scenario/challenge gates, exactly-once XP, accepted-submission uniqueness, self-review prevention, Atlas suite | Tested |
| Atlas authoring | Admin-only draft writes, version snapshots, publication gates, prerequisite cycle checks | Tested |
| Evidence uploads | Chunked size-bound writes, SHA-256 addressing, quotas, allowlisted types, path rejection, quarantine, visibility tiers, audited review | Tested |
| Treasury procurement | Separate USD budget, category checks, MFA approval, receipt cap, real inventory creation, audited state | Tested |
| Treasury Shop | Asset-backed listings, DC ledger payment, stock reservation, delivery ownership, refunds, dispute review | Tested |
| Physical printing | Print-eligible editions, spec validation, MFA activation authorization, DC payment, production states, reprint/refund | Tested |
| Sanctions | Reviewer proposal, MFA approval, suspension session revocation, independent appeals, expiry reactivation | Tested |
| Community objectives | Verified-source progress, MFA administration, one-time XP settlement, window expiry | Tested |
| Profiles | Private default, consent flags, verified picture evidence, no balances or grades | Tested |
| Mastery | Administrator award under MFA, evidence note, audit, member notice | Tested |
| Abuse review | Reviewer-only queue, immutable decisions, deduplicated scans | Tested |
| Content proposals | Member-authored briefs, reviewer decision, bounty linkage, self-review prevention | Tested |
| Evidence scanning and retention | Operator scanner adapter, legal holds, tombstone purge | Tested |
| Print handoff | Batch CSV export, carrier/tracking fields, treasury authorization | Tested |
| Service marketplace | Attested listings, escrow hold, delivery, completion, dispute resolution, self-order prevention | Tested |
| Asset lifecycle | Inspections, custody, condition, damage, loss, depreciation, reconciliation, independent disposal | Tested |
| Sanction penalties | Schedule-capped deduction, treasury settlement, appeal refund, nonnegative balance | Tested |
| Deadline suspensions | Organization, project, and individual extensions with original/revised dates and authorization | Tested |
| Defences | Reviewer scheduling, questions, participant responses, decline, understanding score | Tested |
| Verification records | Manual tests, checklist, report evidence, source inspection, benchmarks, reproducibility, isolated execution | Tested |

## 2. Open risks

| Risk | Current state | Consequence | Mitigation before live operation |
|---|---|---|---|
| No independent security audit or penetration test | Not performed | Unknown exploitable defects | Commission an external review |
| No live TLS or production deployment exercised | Loopback HTTP in tests; release artifact and server runbook are available | Credential and session exposure if deployed plainly | Terminate TLS at a reviewed reverse proxy; verify cookies, headers, and the runbook checks |
| Release artifacts are checksummed, not signed | SHA-256 file beside the archive; no signed tag or artifact | A compromised publishing account could replace both files | Verify from a trusted channel; protect the account; add signed artifacts later |
| In-process rate limiting only | 600 API requests/minute/IP plus 5 login/MFA failures per 5 minutes per IP+username | Restart clears limits; not shared across processes; proxy IP aggregation | Add a shared limiter at the proxy or in PostgreSQL/Redis for multi-instance deployments |
| Synchronous Drogon ORM calls | Each request holds a thread while waiting on PostgreSQL | Throughput and DoS resilience are limited | Keep transactions short; scale vertically; a local load baseline is recorded |
| No database row-level security | Organization scope is application-enforced | A missing filter would not be blocked by the database | Accepted residual; add RLS if the deployment becomes multi-tenant with untrusted database clients |
| Signed snapshots are not notarised | Ed25519-signed snapshots with an optional append-only anchor file | A host operator controlling DB and anchor can still hide a rewrite | Export anchors to an independent sink or notary |
| Backup and restore drill | Passed against a scratch database | `pg_dump` + `pg_restore`; counts matched | Encrypt dumps and re-verify the audit head after a restore |
| No high availability | Single PostgreSQL primary | Outage stops the service | Decide and document; use backups and maintenance windows |
| Evaluator seat enforcement gap | Two active evaluator seats and two approving evaluators are required for `MONETARY_POLICY` and `EXTRAORDINARY` categories | A proposal fails rather than passing with vacant seats | Keep evaluator seats filled and monitor the tally |
| Governance deadline gap | Notice, voting deadline, and effective date are implemented; the worker runs every 15 seconds | A stopped worker delays closure and execution; failed execution retries without a failure counter | Monitor worker ticks and add an alert on repeated execution failure |
| Auction close scheduler | Automatic scheduler runs every 15 seconds | A crash or long lag can delay settlement | Monitor scheduler lag; close manually through the authorized route |
| WebSocket push | Session-checked org-wide events with redacted payloads; clients refetch scoped data | Event metadata is still visible to connected members | Keep payloads redacted and revalidate sessions |
| Evidence malware scanning is manual | Uploads are quarantined, allowlisted, size-bound, and reviewed by an administrator or auditor; no scanner is configured | A malicious file could be verified by mistake | Connect an approved scanner and keep quarantine review independent |
| Recovery codes are out-of-band | Administrators issue codes after identity verification; codes are single-use, expiring, hashed, and audited | A compromised administrator can take over an account | Protect administrator accounts, review recovery audit events, rotate duties |
| IE11 is retired | ES5 bundle parse verified; runtime not tested | Old browser has no security updates | Isolate old machines; plan a modern baseline |
| Sanitizers | ASan/UBSan and clang-tidy pass on Linux in CI; TSan passed under WSL (181 unit + 175 domain tests) | Windows-local concurrent paths are not instrumented | Keep the TSan job green and rerun after concurrency changes |
| C++ dependency scanning incomplete | JavaScript audit, license inventory, and partial SBOM run in CI; C++ dependencies are fetched by tag | Supply-chain risk is partially unmeasured | Pin fetched artifacts by hash and add a C++ advisory scan |
| No privacy, legal, or tax review | Not performed | Compliance obligations are unresolved | Obtain review before real student or financial data |
| No accessibility audit | Playwright checks layout only | WCAG conformance is unknown | Audit before claiming conformance |
| No certification | None claimed | Users may over-trust the system | Keep claims limited to the dated test record |

## 3. Controls that are partially tested

- Authorization: representative IDOR, cross-organization, and privilege
  escalation paths are covered. The full role and resource matrix is not.
- XSS: a stored payload is rendered as plain text, and the frontend uses
  `textContent`. Other output contexts and browser quirks are not exhaustively
  tested.
- Audit: the anchored verifier passes within its scan bound. Tamper detection
  for truncation beyond the bound and head replacement by a database operator
  is not covered.
- Rate limiting: login is covered. Order spam, report export, and global
  request limits are not.
- MFA: enrollment, login, and disable are covered for the test accounts.
  Recovery, reset, and lost-device procedures are not implemented as a tested
  flow.
- Privacy: export and member pseudonymization are covered. Retention
  enforcement and downstream copies are not.
- Session management: login, logout, and expiry are covered. Rotation on
  privilege change and logout-all are not implemented as tested flows.

## 4. Gates before live operation

Do not expose the system to the public internet, real student data, or real
assets until these gates are closed or explicitly accepted in writing by the
deployment owner:

- [x] Re-run the full suites after `007_security_hardening.sql` and the auth/MFA
      hardening land; record the result (23 smoke, 12 extended, 8 XP/Archive,
      10 Build Lab, 8 Build Lab authoring, 10 AI subsidy, 8 lifecycle, 10 Atlas,
      7 Atlas authoring, 11 evidence, 5 governance timers, 11 treasury,
      7 printing, 5 sanctions, 4 community objectives, 6 profiles, 4 abuse,
      4 content proposals, 4 services, 5 asset lifecycle, 3 penalties,
      2 deadline suspensions, 4 defences, 2 verification records, 4 evidence
      retention, 7 database integrity, 3 accessibility scans, load and restore
      drills, 5 member browser flows, 181 unit tests on 2026-12-11).
- [ ] Independent security review and penetration test completed, findings
      triaged.
- [ ] Threat model reviewed with an independent reviewer.
- [ ] TLS reverse proxy deployed; cookies, headers, redirects, and proxy limits
      verified.
- [ ] Global request limiting and per-endpoint quotas in place.
- [ ] Login throttling durability and multi-process behavior decided.
- [x] ASan, UBSan, clang-tidy, ThreadSanitizer, JavaScript dependency audit,
      license inventory, and SBOM executed in CI (run 48535732939).
- [x] ThreadSanitizer executed: 181 unit and 175 domain tests passed under WSL
      on 2026-12-10; the Linux TSan CI job also passes.
- [x] Backup and restore drill completed against a live restored instance,
      with audit chain verification.
- [ ] Monitoring, alerting, log retention, and incident response runbook in
      place.
- [x] High availability and failover decision recorded: single primary for club
      scale (ADR-013).
- [x] Evaluator seat enforcement and governance deadline handling completed.
- [x] Signed audit snapshots implemented; external notarization remains an
      optional future control.
- [ ] Privacy, legal, and tax reviews completed for the intended use.
- [ ] Student-data approvals, parent notice, and consent requirements confirmed
      for classroom use.
- [x] IE11 support decision recorded: not a runtime target (ADR-012); modern
      browser baseline.
- [x] Automated axe-core accessibility scans pass in light and dark themes;
      manual assistive-technology review remains external.
- [x] Native Linux and Windows release artifacts published with SHA-256
      checksums, runtime manifests or bundled DLLs, and both database backends;
      verify them on the target host.
- [ ] Deployment owner has accepted the remaining limitations in
      [docs/development/KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md).

## 5. Claim limits

- No certification, FTC approval, legal compliance, or guaranteed value is
  claimed.
- No statement in this file should be read as a guarantee that the system is
  secure against a determined attacker.
- The audit chain is tamper-evident, not tamper-proof.
- DCPI is an indicative index, not a conversion rate.
- Classroom balances are simulated and have no monetary value.

## Related documents

- [Test results](TEST_RESULTS.md)
- [Implementation status](IMPLEMENTATION_STATUS.md)
- [Threat model](docs/security/THREAT_MODEL.md)
- [Known limitations](docs/development/KNOWN_LIMITATIONS.md)
- [Security policy](SECURITY.md)
- [Next steps](docs/development/NEXT_STEPS.md)

