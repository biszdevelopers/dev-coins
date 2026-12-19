# Threat Model

This document describes the threat model for DCMS. It records the design
requirements, the controls exercised by the verification record of 2026-12-01,
and the risks that remain. It is not a completed security assessment, and no
control is claimed beyond the evidence in [TEST_RESULTS.md](../../TEST_RESULTS.md)
and [SECURITY_STATUS.md](../../SECURITY_STATUS.md). No certification is
claimed.

Related documents:

- [Security policy](../../SECURITY.md)
- [Security status](../../SECURITY_STATUS.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)

## 1. Scope and assumptions

In scope:

- the DCMS server, database schema, browser client, and deployment topology;
- the ledger, governance, marketplace, asset, bounty, index, and audit
  functions;
- organization isolation and simulation separation;
- personal data handled by the system.

Assumptions:

- The server runs on a host controlled by the deploying organization.
- PostgreSQL is reachable only from the application and authorized operators.
- TLS is terminated at a reverse proxy.
- The database is not exposed to the public internet.
- The operating system and database are patched by the operator.
- Backups exist and are protected.
- At least one independent reviewer examines the system before live operation.

Out of scope:

- endpoint malware, browser extensions, and compromised member devices;
- a malicious hosting provider with hypervisor or memory access;
- a database superuser who rewrites data and the audit chain;
- physical theft or fire beyond custody and backup procedures;
- nation-state attacks;
- legal, tax, or regulatory compliance by itself.

## 2. Assets

| Asset | Why it matters | Impact if compromised |
|---|---|---|
| DC balances and ledger entries | Members rely on them; they define supply | Financial loss, loss of trust, inability to reconcile |
| Governance proposals and votes | Legitimacy of issuance and retirement | Unauthorized supply changes, disputed decisions |
| Marketplace orders, trades, escrow | Fair exchange of goods for DC | Theft, stuck funds, manipulated prices |
| Club asset inventory and valuations | Basis for issuance and custody | Over-issuance, loss of property, fraud |
| Audit events and hash chain | Evidence of what happened | Concealment, inability to investigate |
| Credentials, sessions, MFA secrets | Account access | Impersonation, unauthorized actions |
| Personal data, especially student data | Privacy and legal duties | Harm, notification duties, loss of trust |
| Index observations and snapshots | Purchasing-power indicator | Misleading disclosures, asset mispricing |
| Service availability | Members need access to records | Disruption, missed deadlines, disputes |
| Backups and logs | Recovery and investigation | Data loss, inability to investigate |

## 3. Actors

| Actor | Capability | Trust level |
|---|---|---|
| Unauthenticated internet user | Can reach the public endpoint | Untrusted |
| Member | Authenticated participant | Limited trust |
| DMC member | Votes on monetary proposals | Privileged, accountable |
| Evaluator | Votes and reviews valuations | Privileged, independent |
| Administrator | Manages accounts and operations | Privileged, not a vote |
| Market administrator | Moderates markets | Limited privileged |
| Bounty reviewer | Reviews submissions | Limited privileged |
| Auditor | Read-only financial and governance access | Trusted for confidentiality |
| Member of another organization | Authenticated elsewhere | Untrusted for this organization |
| Database operator | Direct database access | Highly privileged |
| Hosting provider | Infrastructure access | Contractual trust |
| Dependency or build attacker | Can influence code | Untrusted |
| Physical custodian | Holds club assets | Trusted with controls |
| Student or minor | Member with additional privacy needs | Limited trust |

## 4. Trust boundaries

1. **Browser to server.** All input is untrusted. Authentication and CSRF
   checks happen here.
2. **Server to database.** The application has broad SQL access; the boundary
   is enforced by code review, parameterized queries, and database roles.
3. **Organization to organization.** A session belongs to one organization.
   Cross-organization identifiers must fail closed.
4. **Live to simulation.** `LIVE` and `GAME_SIMULATION` records must not mix in
   reporting, issuance, or index calculation.
5. **Application to administration.** Operational admin rights do not imply
   monetary authority. DMC votes are separate.
6. **Build to runtime.** Dependencies and build artifacts are a supply-chain
   boundary.
7. **Records to physical assets.** A database record does not prove physical
   custody.
8. **System to external legal process.** A court order or regulatory demand is
   handled outside normal application flows and recorded.

## 5. STRIDE threats and controls

IDs are for tracking. Status uses the project labels: implemented, tested,
partially tested, not tested, and deferred. "Tested" means covered by a dated
suite, not proven for every path.

### 5.1 Spoofing

| ID | Threat | Controls | Status |
|---|---|---|---|
| S-1 | Credential stuffing or password guessing | Argon2id hashing, login throttling (5 failures per 5 minutes per IP and username), uniform error messages, TOTP MFA for privileged actions | Partially tested; account lockout and timing analysis are deferred |
| S-2 | Session token theft | Opaque random tokens, only token hash stored, `HttpOnly`, `SameSite=Strict`, `Secure` when configured, expiry | Implemented; tested for login, logout, and expiry; rotation on privilege change and logout-all are deferred |
| S-3 | Phishing or admin impersonation | TOTP MFA, no credentials in URLs, clear login origin, member education | Partially tested; MFA is tested, anti-phishing process is not |
| S-4 | User enumeration | Uniform invalid-credential response, no "user not found" distinction | Partially tested; timing side channels were not measured |
| S-5 | Forged internal request | Server-side session lookup and CSRF token; client headers are not trusted | Implemented; tested by the smoke suite |

### 5.2 Tampering

| ID | Threat | Controls | Status |
|---|---|---|---|
| T-1 | SQL injection | Parameterized SQL only; no string-built queries; least-privilege DB role; input validation | Implemented; tested for covered endpoints, including SQL injection on login; no static-analysis result |
| T-2 | Ledger entry edit or delete | `ledger_entries` append-only trigger; no update/delete path; hash chain | Implemented; tested |
| T-3 | Audit event rewrite | Append-only trigger, per-organization hash chain, `audit_heads`, anchored verifier | Implemented; tested for genesis anchor, sequence continuity, and head hash; bounded scan and Ed25519 snapshots; external notarization remains optional |
| T-4 | Vote or proposal tampering | Server-side authorization, no edit endpoint after creation, one vote per member, audit event, integer threshold calculation | Implemented; tested |
| T-5 | Order book manipulation | Server validation, price-time priority, per-market lock, self-trade prevention, audit | Implemented; tested |
| T-6 | Duplicate execution | Idempotency key for transfers and orders, proposal row lock, status check, one-vote constraint | Implemented; partially tested |
| T-7 | Configuration tampering | Role checks, audit of changes, no direct database edits | Implemented; partially tested |
| T-8 | Backup tampering | Encrypted backups, access control, checksum, restore verification | Deferred; scripts exist, no restore drill |

### 5.3 Repudiation

| ID | Threat | Controls | Status |
|---|---|---|---|
| R-1 | Member denies an action | Authenticated actor recorded, audit event, canonical timestamp | Implemented; partially tested; no request ID |
| R-2 | Trade or auction dispute | Trade record, escrow state, dispute case, independent resolver, recusal | Implemented; tested for auction dispute and refund |
| R-3 | DMC denies a vote | Vote record with voter, reason, conflict disclosure, audit event | Implemented; tested |
| R-4 | Admin denies a change | Audit event and access log | Implemented; partially tested |

### 5.4 Information disclosure

| ID | Threat | Controls | Status |
|---|---|---|---|
| I-1 | Cross-organization data access | Mandatory `organization_id` scope, session binding, not-found response, authorization tests | Implemented; tested for wallet IDOR and cross-organization access |
| I-2 | Public exposure of member balances | Balances private by default; role-based reporting; aggregate public stats | Implemented; partially tested |
| I-3 | Secrets in errors or logs | Generic boundary errors, no password or token logging | Implemented; partially tested; log redaction was not audited |
| I-4 | Backup or database file exposure | Encrypted storage, restricted network, separate credentials, restore audit | Deferred |
| I-5 | Student data exposure | Minimization, pseudonyms, access control, retention, no third-party scripts | Partially tested; privacy export and deletion request are tested; school review is outstanding |
| I-6 | Re-identification from aggregates | Minimum group size, suppression, no small-cell reporting | Partially tested; public stats are aggregate; small-cell suppression was not tested |
| I-7 | Index or asset data leak | Role-based access; published summaries only | Partially tested |

### 5.5 Denial of service

| ID | Threat | Controls | Status |
|---|---|---|---|
| D-1 | Login or order spam | Login throttling, CSRF, quotas | Partially tested; login throttle is tested, global and order limits are not implemented |
| D-2 | Expensive queries | Pagination, indexes, query limits, timeouts | Partially tested; no load test |
| D-3 | Connection exhaustion | Connection pool limits, request timeouts, monitoring | Partially tested; no load test |
| D-4 | Per-market lock contention | Short transactions, per-market serialization, monitoring; residual throughput limit | Residual |
| D-5 | Large export or report | Size limits, authorization | Not tested |
| D-6 | DDoS | Reverse proxy and hosting controls; not fully solved by the application | Operational |

### 5.6 Elevation of privilege

| ID | Threat | Controls | Status |
|---|---|---|---|
| E-1 | IDOR or missing authorization | Server-side check on every resource, organization scope, deny by default, tests | Implemented; tested for wallet IDOR and privilege escalation |
| E-2 | CSRF | Session-bound CSRF token, `SameSite=Strict`, no reliance on `SameSite` alone | Implemented; tested |
| E-3 | XSS | `textContent`, output encoding, CSP, no untrusted HTML, no uploads | Implemented; tested with a stored-XSS payload rendered as plain text |
| E-4 | Role confusion | Explicit role checks; `ADMIN` does not imply DMC vote | Implemented; tested |
| E-5 | Self-granted role | Role grant requires an authorized actor, audit, no self-grant | Implemented; tested by the privilege-escalation case |
| E-6 | Admin abuse | Separation of duties, DMC approval for monetary actions, audit, emergency limits | Implemented; partially tested; no independent oversight |
| E-7 | Path traversal or file read | No uploads or file serving in the first version | Deferred; no upload surface |

### 5.7 Business logic and domain threats

| ID | Threat | Controls | Status |
|---|---|---|---|
| B-1 | Negative member balance | Database trigger; service check; tests | Implemented; tested |
| B-2 | Unbalanced ledger transaction | Deferred constraint trigger requiring at least two entries and zero sum | Implemented; tested |
| B-3 | Envelope bypass | Remaining amount check at execution; consumption record; audit | Implemented; tested |
| B-4 | Quorum or threshold bypass | Integer calculation; 6666 bps two-thirds default; evaluator participation; recusal exclusion | Partially tested; exact 2-of-3 passes; execution can occur before all members vote; evaluator-seat enforcement remains a gap |
| B-5 | Self-trade or wash trade | Matching rule skips the member's resting order; `trades` check; audit | Implemented; tested |
| B-6 | Index manipulation | Weighted median, minimum trades/categories/members, exclusion reasons, stale flag, audit | Implemented; tested; no external calibration |
| B-7 | Asset overvaluation | Comparables, condition grade, haircut, evaluator, DMC approval, inventory record | Implemented; tested; valuation remains subjective |
| B-8 | Simulated and live data mixing | Organization profile, `simulated` flags, separate queries, UI banner | Implemented; API scoping tested; full classroom flow is not in the suites |
| B-9 | Bounty fraud or undisclosed AI work | Rubric, revision cycle, demonstrated understanding, reviewer record | Implemented; tested for revision and reward; understanding review is a human process |
| B-10 | Misleading disclosure | Disclosures, required review, complaint process | Implemented; tested |
| B-11 | Unauthorized issuance or retirement | DMC-only workflow, proposal record, execution lock, audit | Implemented; tested, including atomic issuance and retirement |
| B-12 | Double-spend of market holdings | Holdings escrow at order placement; per-market serialization; constraints | Implemented; tested with a concurrent double-spend race |
| B-13 | Escrow release to wrong party | Dispute case, independent resolver, recusal, audit | Implemented; tested for auction dispute and refund |
| B-14 | Stale index used in valuation | Stale flag blocks formula issuance; fallback requires extraordinary approval | Implemented; tested for the stale path; no external calibration |

### 5.8 Supply chain

| ID | Threat | Controls | Status |
|---|---|---|---|
| SC-1 | Malicious dependency | Pin versions, review, vulnerability scan, SBOM where possible | Partially tested; JS versions are pinned; C++ fetches use tags but not hashes; scans are not recorded |
| SC-2 | Compromised build | Controlled CI, artifact hashes, reproducible build goal, review | Partially tested; CI definitions exist, no recorded provenance |
| SC-3 | Unpinned fetch at build | Development fetch of Drogon/GoogleTest documented as a risk; release should use pinned artifacts | Known limitation |
| SC-4 | Tampered release | Signed release or published hashes | Deferred |

### 5.9 Physical and insider

| ID | Threat | Controls | Status |
|---|---|---|---|
| P-1 | Asset loss or theft | Custody record, physical counts, dual control for high-value items, insurance | Operational |
| P-2 | Valuation collusion | Independent evaluator, comparables, haircut, DMC vote, audit | Partially tested; collusion is not testable in software |
| P-3 | DMC collusion | Quorum with evaluator, two-thirds for extraordinary, public records, external audit | Partially tested; 2-of-3 passes at 6666 bps; evaluator-seat enforcement remains a gap |
| P-4 | Database operator rewrites history | Restricted access, audit chain, external anchoring future; residual | Residual |

## 6. Control summary

| Control family | Examples |
|---|---|
| Authentication | Argon2id, TOTP MFA, session expiry, login throttling (login only) |
| Session | Hashed tokens, `HttpOnly` and `SameSite=Strict` cookies, CSRF tokens |
| Authorization | Server-side checks, organization scope, role matrix, deny by default |
| Input | Validation, canonicalization, integer money parsing, parameterized SQL |
| Output | `textContent`, output encoding, CSP, no untrusted HTML |
| Data integrity | Double-entry, deferred balance constraint, append-only triggers, idempotency |
| Governance | DMC-only issuance, quorum, thresholds, recusal, execution lock |
| Audit | Append-only events, anchored hash chain, auditor verification |
| Isolation | Organization scope, live/simulation separation |
| Operations | TLS design (not exercised), backups (restore not exercised), patching, dependency scans (not recorded) |
| Privacy | Minimization, retention, access control, export and deletion request |
| Physical | Custody records, counts, dual control |

## 7. Residual risks

| Residual risk | Why it remains | Mitigation or decision |
|---|---|---|
| Hash chain is not immutable | A database operator can rewrite events and recompute the chain | Treat as tamper-evident; Ed25519-signed snapshots are implemented, but external notarization is deferred |
| Audit verifier is bounded | It scans at most 10000 events per call and reports `chain_complete = false` beyond that | Run a paginated or offline verification for larger chains |
| In-process rate limiting | The global limiter is 600 requests/minute/IP and login failures have a separate throttle; both reset on restart and are not shared across processes | Add proxy limits and a shared store before multi-process scale-out |
| No independent security review | Internal tests are not a penetration test | Commission an external review before live operation |
| No penetration test | No adversarial assessment has been performed | Same gate as above |
| No live TLS or production deployment exercised | The recorded tests used loopback HTTP; the release artifact and server runbook are available | Deploy behind TLS and verify cookies, headers, proxy limits, and the runbook checklist |
| Sanitizers and static analysis are automated, not independently reviewed | ASan/UBSan, clang-tidy, TSan, dependency audit, and SBOM run in CI; TSan also passed 181 unit + 175 domain tests under WSL | Repeat per release, triage findings, and add independent review |
| TSan coverage is Linux-only | TSan runs in the Linux Security workflow and under WSL; Windows is not instrumented | Keep the Linux job green and rerun after concurrency changes |
| Synchronous database access | Every request waits on PostgreSQL; throughput and DoS resilience are limited | Keep transactions short; scale vertically; a local load baseline is recorded |
| Rate limiting is in-process | The global limiter is 600 requests/minute/IP, with separate login/MFA throttles; counters reset on restart | Keep proxy limits and consider a shared store for multiple processes |
| Real-time clients may still poll | Exchange and member views may poll while the outbox/WebSocket channel carries authorized events | Keep payloads redacted and use polling as a fallback |
| Auction close depends on the scheduler | The scheduler closes due auctions every 15 seconds; manual close remains available | Monitor scheduler lag and keep the manual route |
| Audit snapshots are not externally notarized | Ed25519 snapshots and an optional append-only anchor are implemented | Export anchors to an independent sink for stronger assurance |
| No database row-level security | Organization scope is enforced in application queries and constraints | Add RLS as defense in depth, or record the accepted residual |
| Production restore is not exercised on every host | A scratch restore and second-server drill passed; production restore is a manual procedure | Run the runbook restore drill against the operator host |
| Single PostgreSQL primary | No automatic failover | Backups, restore drills, maintenance windows; HA decision required |
| Per-market lock | Matching throughput per market is limited | Accept for club scale; partition or redesign later |
| Insider collusion | DMC members can coordinate | Evaluator requirement, public records, external audit, rotation |
| Evaluator seats must stay filled | Two active seats and two approvals are enforced for constitutional categories | Keep seats filled and monitor tallies |
| Governance worker cadence | Notice, voting deadline, effective date, and a 15-second worker are implemented; a stopped worker delays execution | Monitor worker ticks and add an alert on repeated failures |
| Thin market manipulation | A few trades can move DCPI | Minimums, median, stale flag, audits; not eliminated; no external calibration |
| Asset valuation is subjective | Comparables and judgment vary | Haircut, evaluator, DMC approval; not a guarantee of sale value |
| Physical custody | Records do not guarantee the asset exists | Counts, dual control, insurance |
| IE11 is retired | The baseline browser no longer receives security updates | Isolate old machines; plan a modern baseline; IE11 runtime not tested |
| Automated accessibility coverage only | Axe scans pass in light and dark themes; a manual assistive-technology review has not been performed | Complete a manual review before claiming conformance |
| Evidence scanning is operator-configured | Chunked, content-addressed, quarantined uploads; no scanner is configured by default | Configure a scanner and keep quarantine review independent |
| C++ memory safety | Manual memory management | RAII, ASan/UBSan, clang-tidy, and TSan results recorded; independent review remains |
| Legal and privacy risk | Software cannot establish compliance | Independent counsel and school approval |
| No certification | No audit has been performed | Do not claim one |

## 8. Verification approach

Performed on 2026-12-10 (see [TEST_RESULTS.md](../../TEST_RESULTS.md)):

1. **Unit and security tests** for Money parse/format, ledger posting rules,
   thresholds, weighted median, Fisher, valuation, canonical JSON, matching,
   password hashing, TOTP, and encryption helpers: 130 cases passed.
2. **API smoke suite**: 23 of 23 passed, including SQL injection on login,
   wallet IDOR, CSRF, privilege escalation, stored XSS rendered as plain text,
   oversized request, login throttling, audit verification, privacy export and
   pseudonymization, disclosures, and organization-scoped access.
3. **Extended integration suite**: 11 of 11 passed, including MFA lifecycle,
   suspension and pseudonymization, retirement with unanimous rejection,
   exchange cancel and self-trade prevention, concurrent double-spend, auction
   settlement and dispute, asset valuation, and the verified index path.
4. **Browser tests**: 4 of 4 passed in headless Chromium at desktop width and
   375px. The ES5 bundle parses and contains no forbidden runtime APIs.
5. **Simulator self-test**: 10 of 10 scenarios passed with deterministic
   same-seed reports.
6. **Ledger reconciliation**: zero unbalanced transactions and zero wallet-cache
   mismatches after live API flows.

Current browser baseline (2026-12-19): 13 Playwright tests pass, including 50
axe-core WCAG 2.0/2.1 A/AA page scans across light and dark themes, all pages
and tabs, dark-surface checks, 375px and 320px overflow checks, CSP/cache
headers, and login/recovery/MFA/logout flows. Screenshot coverage includes all
41 captured views in both themes. See [TEST_RESULTS.md](../../TEST_RESULTS.md)
section 2.3. Automated checks do not replace manual assistive-technology,
IE11-runtime, or independent security review.

Not yet performed:

- Sanitizers, ThreadSanitizer, static analysis, fuzzing, dependency scans, and
  license review with recorded outputs.
- A load test at expected club size and peak order rate.
- A restore drill against a live restored instance with audit verification.
- An exhaustive authorization matrix for every role and resource.
- An accessibility audit and a real IE11 runtime test.
- An independent security review, penetration test, privacy review, legal
  review, or tax review.
- A post-deployment threat model review.

Results must be recorded with date, commit, environment, and reviewer. This
document does not contain a certification.

## 9. No certification

This threat model is not a certification, audit, penetration test, or
attestation. It does not establish that any control works beyond the dated
tests listed above. Any claim of security must be supported by a specific
assessment with a named assessor, scope, and date.

## Related documents

- [Security policy](../../SECURITY.md)
- [Security status](../../SECURITY_STATUS.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
