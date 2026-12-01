# Threat Model

This document describes the intended threat model for DCMS. It is a design
artifact, not a completed security assessment. No control in this document is
claimed to be tested, and no certification is claimed.

Related documents:

- [Security policy](../../SECURITY.md)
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

IDs are for tracking. A control listed here is a design requirement unless the
status column says otherwise.

### 5.1 Spoofing

| ID | Threat | Controls | Status |
|---|---|---|---|
| S-1 | Credential stuffing or password guessing | Argon2id hashing, rate limiting, account lockout or backoff, uniform error messages, MFA for privileged roles | Planned |
| S-2 | Session token theft | Opaque random tokens, only token hash stored, `HttpOnly` and `Secure` cookies, expiry, rotation on privilege change, logout-all | Session lookup and cookie helper present; login/logout routes and rotation planned |
| S-3 | Phishing or admin impersonation | MFA, no credentials in URLs, clear login origin, member education | Planned |
| S-4 | User enumeration | Uniform responses and timing, no "user not found" distinction | Planned |
| S-5 | Forged internal request | Server-side session lookup and CSRF token; do not trust headers from the client | Planned |

### 5.2 Tampering

| ID | Threat | Controls | Status |
|---|---|---|---|
| T-1 | SQL injection | Parameterized SQL only; no string-built queries; least-privilege DB role; tests | Planned |
| T-2 | Ledger entry edit or delete | `ledger_entries` append-only trigger; no update/delete path; hash chain | Partial schema |
| T-3 | Audit event rewrite | Append-only trigger, per-organization hash chain, `audit_heads`, auditor verification | Writer and verifier present; verifier does not anchor to genesis or compare with the head |
| T-4 | Vote or proposal tampering | Server-side authorization, immutability after voting starts, audit event, exact threshold calculation | Planned |
| T-5 | Order book manipulation | Server validation, price-time priority, per-market lock, self-trade prevention, audit | Planned |
| T-6 | Duplicate execution | Idempotency key, proposal row lock, status check, linked transaction uniqueness | Partial schema |
| T-7 | Configuration tampering | Role checks, audit of changes, no direct database edits | Planned |
| T-8 | Backup tampering | Encrypted backups, access control, checksum, restore verification | Planned |

### 5.3 Repudiation

| ID | Threat | Controls | Status |
|---|---|---|---|
| R-1 | Member denies an action | Authenticated actor recorded, audit event, timestamp, request ID | Planned |
| R-2 | Trade or auction dispute | Trade record, escrow state, dispute case, independent resolver, recusal | Partial schema |
| R-3 | DMC denies a vote | Vote record with voter, reason, conflict disclosure, audit event | Partial schema |
| R-4 | Admin denies a change | Audit event and access log | Planned |

### 5.4 Information disclosure

| ID | Threat | Controls | Status |
|---|---|---|---|
| I-1 | Cross-organization data access | Mandatory `organization_id` scope, session binding, not-found response, authorization tests | Planned |
| I-2 | Public exposure of member balances | Balances private by default; aggregate thresholds; role-based reporting | Planned |
| I-3 | Secrets in errors or logs | Generic boundary errors, redaction, no password/token logging | Planned |
| I-4 | Backup or database file exposure | Encrypted storage, restricted network, separate credentials, restore audit | Planned |
| I-5 | Student data exposure | Minimization, pseudonyms, access control, retention, no third-party scripts | Planned |
| I-6 | Re-identification from aggregates | Minimum group size, suppression, no small-cell reporting | Planned |
| I-7 | Index or asset data leak | Role-based access; published summaries only | Planned |

### 5.5 Denial of service

| ID | Threat | Controls | Status |
|---|---|---|---|
| D-1 | Login or order spam | Rate limiting at proxy and application, quotas, CSRF | Planned |
| D-2 | Expensive queries | Pagination, indexes, query limits, timeouts | Planned |
| D-3 | Connection exhaustion | Connection pool limits, request timeouts, monitoring | Planned |
| D-4 | Per-market lock contention | Short transactions, per-market serialization, monitoring; residual throughput limit | Planned |
| D-5 | Large export or report | Async export, size limits, authorization | Planned |
| D-6 | DDoS | Reverse proxy and hosting controls; not fully solved by the application | Operational |

### 5.6 Elevation of privilege

| ID | Threat | Controls | Status |
|---|---|---|---|
| E-1 | IDOR or missing authorization | Server-side check on every resource, organization scope, deny by default, tests | Planned |
| E-2 | CSRF | Session-bound CSRF token, re-auth for sensitive actions, no reliance on `SameSite` alone | Planned |
| E-3 | XSS | `textContent`, output encoding, CSP, no untrusted HTML, no uploads | Planned |
| E-4 | Role confusion | Explicit role checks; `ADMIN` does not imply DMC vote; capability matrix | Planned |
| E-5 | Self-granted role | Role grant requires authorized actor, audit, no self-grant | Planned |
| E-6 | Admin abuse | Separation of duties, DMC approval for monetary actions, audit, emergency limits | Planned |
| E-7 | Path traversal or file read | No uploads or file serving in the first version | Design |

### 5.7 Business logic and domain threats

| ID | Threat | Controls | Status |
|---|---|---|---|
| B-1 | Negative member balance | Database trigger; service check; tests | Partial schema |
| B-2 | Unbalanced ledger transaction | Deferred constraint trigger requiring at least two entries and zero sum | Partial schema |
| B-3 | Envelope bypass | Remaining amount check at execution; consumption record; audit | Planned |
| B-4 | Quorum or threshold bypass | Exact integer calculation; evaluator requirement; recusal exclusion; audit | Planned |
| B-5 | Self-trade or wash trade | Matching rule cancels self-trade; `trades` check; audit | Partial schema |
| B-6 | Index manipulation | Weighted median, minimum trades/categories/members, exclusion reasons, stale flag, audit | Planned |
| B-7 | Asset overvaluation | Comparables, condition grade, haircut, evaluator, DMC approval, inventory record | Planned |
| B-8 | Simulated and live data mixing | Organization profile, `simulated` flags, separate queries, UI labels | Partial schema |
| B-9 | Bounty fraud or undisclosed AI work | Rubric, revision cycle, demonstrated understanding, reviewer record | Planned |
| B-10 | Misleading disclosure | Claims register, required disclosures, review, complaint process | Planned |
| B-11 | Unauthorized issuance or retirement | DMC-only workflow, proposal record, execution lock, audit | Planned |
| B-12 | Double-spend of market holdings | Holdings escrow at order placement; per-market serialization; constraints | Planned |
| B-13 | Escrow release to wrong party | Dispute case, independent resolver, recusal, audit | Planned |
| B-14 | Stale index used in valuation | Stale flag blocks formula issuance; fallback requires extraordinary approval | Planned |

### 5.8 Supply chain

| ID | Threat | Controls | Status |
|---|---|---|---|
| SC-1 | Malicious dependency | Pin versions, review, vulnerability scan, SBOM where possible | Planned |
| SC-2 | Compromised build | Controlled CI, artifact hashes, reproducible build goal, review | Planned |
| SC-3 | Unpinned fetch at build | Development fetch of Drogon/GoogleTest documented as a risk; release should use pinned artifacts | Known limitation |
| SC-4 | Tampered release | Signed release or published hashes | Planned |

### 5.9 Physical and insider

| ID | Threat | Controls | Status |
|---|---|---|---|
| P-1 | Asset loss or theft | Custody record, physical counts, dual control for high-value items, insurance | Operational |
| P-2 | Valuation collusion | Independent evaluator, comparables, haircut, DMC vote, audit | Planned |
| P-3 | DMC collusion | Quorum with evaluator, two-thirds for extraordinary, public records, external audit | Partial policy |
| P-4 | Database operator rewrites history | Restricted access, audit chain, external anchoring future; residual | Residual |

## 6. Control summary

| Control family | Examples |
|---|---|
| Authentication | Argon2id, MFA, session expiry, login rate limit |
| Session | Hashed tokens, secure cookies, CSRF tokens, rotation |
| Authorization | Server-side checks, organization scope, role matrix, deny by default |
| Input | Validation, canonicalization, integer money parsing, parameterized SQL |
| Output | `textContent`, output encoding, CSP, no untrusted HTML |
| Data integrity | Double-entry, deferred balance constraint, append-only triggers, idempotency |
| Governance | DMC-only issuance, quorum, thresholds, recusal, execution lock |
| Audit | Append-only events, hash chain, auditor verification, access logging |
| Isolation | Organization scope, live/simulation separation |
| Operations | TLS, backups, restore tests, patching, dependency scans |
| Privacy | Minimization, retention, access control, export and deletion |
| Physical | Custody records, counts, dual control |

## 7. Residual risks

| Residual risk | Why it remains | Mitigation or decision |
|---|---|---|
| Hash chain is not immutable | A database operator can rewrite events and recompute the chain | Treat as tamper-evident; external anchoring is future work |
| Audit verifier is not fully anchored | It starts from the first stored event and does not compare the final hash with `audit_heads`; it checks a bounded number of events | Fix before relying on the verifier for an audit |
| No application rate limiting yet | The health route is the only route, but login and write routes will need limits | Add proxy and application limits before those routes are exposed |
| No end-to-end HTTP routes | Most services are not reachable, so their controls are not exercised | Wire routes behind tests before claiming a workflow exists |
| No recorded test results | The test directory is absent and CI results are not recorded in this repository | Run and record builds, tests, sanitizers, and scans |
| TSan is not in the CI matrix | CI currently defines ASan/UBSan jobs; TSan is a design requirement | Add a TSan job for concurrency-sensitive code |
| Synchronous database access | Every request waits on PostgreSQL; throughput and DoS resilience are limited | Keep transactions short; scale vertically; revisit if load requires |
| IE11 is retired | The baseline browser no longer receives security updates | Isolate old machines; plan a modern baseline; do not expose IE11 clients to the public internet without controls |
| Single PostgreSQL primary | No automatic failover | Backups, restore drills, maintenance windows |
| Per-market lock | Matching throughput per market is limited | Accept for club scale; partition or redesign later |
| Insider collusion | DMC members can coordinate | Evaluator requirement, public records, external audit, rotation |
| Thin market manipulation | A few trades can move DCPI | Minimums, median, stale flag, audits; not eliminated |
| Physical custody | Records do not guarantee the asset exists | Counts, dual control, insurance |
| No independent review yet | The system is under implementation | Gate before live operation |
| No certification | No audit has been performed | Do not claim one |
| No file uploads | Evidence is handled out of band | Document the external process |
| C++ memory safety | Manual memory management | RAII, sanitizers, static analysis, review |
| Retired browser and no framework | Frontend maintenance burden | Keep the UI small; test on target hardware |
| Legal and privacy risk | Software cannot establish compliance | Independent counsel and school approval |

## 8. Verification approach

Intended verification, not completed work:

1. **Unit tests** for Money parse/format, ledger posting rules, thresholds,
   weighted median, Fisher index, and matching edge cases.
2. **Property tests** for invariants: sum of entries is zero, supply equals the
   negative of control accounts, transfers do not change supply, no negative
   member balance.
3. **Integration tests** with PostgreSQL for triggers, deferred constraints,
   concurrency, idempotency, and organization isolation.
4. **Authorization matrix tests** for every role and resource, including
   cross-organization and simulation boundaries.
5. **Concurrency tests** for duplicate execution, matching, escrow, and
   concurrent votes.
6. **Golden tests** for audit chain construction and tamper detection.
7. **Fuzzing** for money parsing and any structured input parser.
8. **Sanitizers**: ASan, UBSan, and TSan on supported builds.
9. **Static analysis** and warning-clean builds.
10. **Dependency scans** and license review.
11. **Backup restore test** with audit chain verification.
12. **Load test** for expected club size and peak order rate.
13. **Independent security review** before live operation.
14. **Threat model review** after any material design change.

Results must be recorded with date, commit, environment, and reviewer. This
document does not contain test results.

## 9. No certification

This threat model is not a certification, audit, penetration test, or
attestation. It does not establish that any control works. Any claim of
security must be supported by a specific assessment with a named assessor,
scope, and date.

## Related documents

- [Security policy](../../SECURITY.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
