# Security Policy

DCMS handles financial records, governance decisions, and potentially student
data. Security defects can cause loss of records, privacy harm, or loss of
trust. This document describes the intended security process. It does not claim
that any control has been tested or certified.

Related documents:

- [Threat model](docs/security/THREAT_MODEL.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [Data protection](docs/privacy/DATA_PROTECTION.md)
- [Legal safeguards](docs/compliance/LEGAL_SAFEGUARDS.md)
- [Known limitations](docs/development/KNOWN_LIMITATIONS.md)

## 1. Reporting a vulnerability

Do not open a public issue for a suspected vulnerability. Do not include
exploit details, personal data, credentials, or student data in a public
channel.

Private reporting contact:

```
[MAINTAINER SECURITY CONTACT - CONFIGURE BEFORE DEPLOYMENT]
```

Before a deployment is used with real data, the maintainer must replace this
placeholder with:

- a monitored private address;
- a PGP key or another encrypted channel;
- an owner and backup owner for triage;
- a published response target.

A placeholder is not a working contact. A deployment without a configured
contact is not ready for live operation.

Please include:

- affected version or commit;
- affected component;
- reproduction steps or a proof of concept;
- impact assessment;
- whether personal data or funds are at risk;
- any suggested fix;
- whether you intend to disclose publicly.

Do not access data that does not belong to you. Do not test against a live
deployment without written authorization. Do not run destructive tests.

## 2. Response process

Intended process:

1. Acknowledge receipt within 5 business days.
2. Triage severity and affected versions.
3. Contain the issue if it is being exploited.
4. Develop and review a fix.
5. Add a regression test.
6. Release the fix and advise deployers.
7. Publish an advisory after deployers have had time to update.
8. Record the incident and lessons learned.

These are targets, not guarantees. No bug bounty is offered unless a separate
program says so in writing.

Coordinated disclosure target: 90 days after acknowledgement, or sooner if a
fix is available and deployers have been notified. The timeline can be
negotiated for complex issues.

## 3. Supported versions

Published Linux and Windows release artifacts are available for evaluation. They
are not certified for live operation; the gates below still apply.

| Version | Status | Support |
|---|---|---|
| Unreleased main branch | Development | Best effort, no stability promise |
| Pre-release builds | Not supported | Use only for development and review |
| Published releases (`v0.3.0` and later) | Pilot / evaluation | Use the exact GitHub Release artifact and checksum; follow the server runbook |
| Earlier releases (`v0.2.0` and earlier) | Superseded | Use `v0.3.0` or later; the legacy UUID-keyed database needs `scripts/transfer-db.py` |
| Live deployment | Not yet authorized | Requires a pinned release and the gates below |

A live deployment must pin a release tag and commit, verify the artifact
checksum, record its dependency manifest, and have a patch procedure. "Latest
main" and unverified mirrors are not supported production sources.

### 3.1 Verify a release artifact

1. Download `dcms-linux-x86_64.tar.gz` on Linux or `dcms-windows-x86_64.zip` on
   Windows, with its `.sha256` file or the combined `SHA256SUMS`, from
   <https://github.com/biszdevelopers/dev-coins/releases>.
2. Run `sha256sum -c dcms-linux-x86_64.tar.gz.sha256` on Linux, or
   `sha256sum -c dcms-windows-x86_64.zip.sha256`, or compare
   `Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256` with the checksum
   on Windows.
3. Check `BUILD-INFO.txt` for the expected tag, commit, build host, and
   compiler.
4. Check `RUNTIME-DEPENDENCIES.txt` and install the listed runtime packages on
   Linux. On Windows, confirm the bundled DLLs are present and run
   `verify-runtime.cmd`.
5. Run `verify-runtime.sh` on the target host.
6. Follow [Server deployment](docs/DEPLOYMENT.md) for PostgreSQL 18 or SQLite 3,
   roles, migrations, Linux systemd or Windows service setup, TLS, upgrades,
   rollback, and backups.

The checksum detects corruption and a mismatch with the published checksum. It
is not a digital signature; a compromised GitHub account could replace both
files. Protect the publishing account and verify the release through a trusted
channel. Signed tags or signed artifacts are not yet part of the pipeline.

## 4. Security gates before live operation

These gates are requirements for a deployment that handles real student data,
real club assets, or public claims. They are not completed by this document.

| Gate | Requirement | Evidence |
|---|---|---|
| Threat model | Documented assets, actors, boundaries, threats, controls, residuals | Reviewed threat model |
| Authorization | Server-side authorization tests for every role and organization boundary | Test report |
| Authentication | Argon2id password hashing, session expiry, CSRF, rate limiting | Code review and tests |
| Injection | Parameterized SQL everywhere; no string-built SQL | Static review and tests |
| Output encoding | No untrusted HTML; `textContent`; CSP | Code review and browser tests |
| Money | Integer minor units; no floating-point settlement; balanced ledger | Unit and property tests |
| Ledger | Deferred balance constraint on PostgreSQL, transaction-time assertion on SQLite, non-negative member balances, append-only triggers | Integration tests on both engines |
| Audit | Hash chain verification, tamper detection, auditor export | Golden tests |
| Concurrency | Per-market serialization, idempotency, duplicate execution prevention | Concurrency tests |
| Isolation | Cross-organization access denied; simulation separated from live | Authorization tests |
| Sanitizers | ASan, UBSan, and TSan runs on supported platforms | ASan/UBSan (clang and gcc) and TSan jobs pass in the Security workflow |
| Static analysis | Compiler warnings clean; static analyzer reviewed | Report |
| Dependencies | Known-vulnerability scan; pinned versions | Scan report |
| Backups | Restore tested; audit chain verified after restore | Restore record |
| Independent review | Security review by someone not on the implementation team | Written report |
| Legal and privacy | Review before real data or public claims | Counsel and privacy records |

OWASP ASVS 5.0 Level 2 is the target baseline. It is a target, not a
certification. A gap analysis must be recorded before claiming alignment.

Current status: the server implements and tests the HTTP routes for auth,
members, ledger, governance, bounties, markets, treasury, index, reports, audit,
privacy, evidence, admin, and related domains on PostgreSQL 18 and SQLite 3.
CTest registers 357 cases, the CI Linux and Windows release jobs build both
native artifacts, and the Security workflow runs sanitizers, static analysis,
and dependency audits. These are engineering results, not a substitute for an
independent review, which has not been performed.

## 5. Threat model summary

Assets:

- DC balances and ledger integrity;
- governance records and vote integrity;
- marketplace orders, trades, and escrow;
- club asset inventory and valuations;
- audit chain and logs;
- credentials, sessions, and MFA secrets;
- personal data, especially student data;
- availability of the service.

Primary trust boundaries:

1. Browser to server.
2. Server to PostgreSQL.
3. One organization to another.
4. Live economy to simulation.
5. Application authorization to administrative action.
6. Build and dependency supply chain to runtime.
7. Physical asset custody to records.
8. External legal, tax, and complaint processes to the system.

Main threats:

- stolen or guessed credentials;
- session theft and CSRF;
- SQL injection and cross-site scripting;
- broken access control and cross-organization access;
- ledger or audit tampering by an insider or database operator;
- duplicate execution of a proposal or trade;
- market manipulation and wash trading;
- index manipulation in a thin market;
- envelope or threshold bypass;
- student data exposure or re-identification;
- dependency compromise;
- denial of service;
- physical loss or misvaluation of assets.

Controls are mapped in [THREAT_MODEL.md](docs/security/THREAT_MODEL.md).

## 6. What is out of scope

The project does not protect against:

- a compromised endpoint, browser extension, or malware on a member's device;
- a database superuser who can rewrite data and the audit chain;
- a hosting provider that can read memory or disk;
- physical theft, fire, or loss beyond backup and custody procedures;
- denial of service beyond basic rate limiting and proxy controls;
- social engineering of administrators or members;
- vulnerabilities in IE11 or another retired browser;
- legal, tax, or regulatory compliance by itself;
- third-party services configured by the deployer;
- loss of data that was never backed up;
- a member sharing their own password or session.

These risks must be managed by the deployer's operations, contracts, insurance,
and legal review.

## 7. Hash chain limits

The audit hash chain is tamper-evident, not tamper-proof.

It can detect an edit when a verifier recomputes the chain and compares it with
a trusted head. It cannot prevent a database operator from rewriting events and
recomputing the chain. External anchoring, a separate append-only log, or
notarization is future work.

The current verifier walks stored events and recomputes hashes, but it starts
from the first stored event and does not compare the final hash with
`audit_heads`. It also checks only a bounded number of events per call. Treat
the verifier as incomplete until those gaps are fixed.

Do not describe the ledger or audit records as absolutely immutable.

## 8. Secrets and data handling

- Never commit passwords, API keys, private keys, session tokens, or student
  data.
- Use environment variables or a secret store for deployment secrets.
- Do not log passwords, tokens, full request bodies containing personal data,
  or database connection strings.
- Use parameterized SQL.
- Use `textContent` for untrusted text in the browser.
- Do not add file uploads without a separate security review.
- Do not add third-party scripts without reviewing CSP and data flows.
- Rotate secrets after any suspected exposure.

## 9. Dependency and supply chain

- Pin dependency versions.
- Review new dependencies before adding them.
- Run a vulnerability scan before release.
- Keep build and runtime dependencies separate where practical.
- Generate an SBOM when the release process supports it.
- Review transitive dependencies for licenses and known issues.
- Do not fetch unpinned code at runtime.

The CMake build fetches Drogon v1.9.9 and GoogleTest v1.14.0 at configure time
when they are not installed. The GitHub Actions release workflow uses those
pinned tags, records the Drogon version in `BUILD-INFO.txt`, and publishes a
SHA-256 checksum with the archive. Tags are not content-addressed, so the build
still trusts the upstream Git tags. A future release build should use
content-addressed dependency artifacts with recorded hashes and a signed release
artifact.

## 10. Incident response

1. Preserve evidence.
2. Contain the incident.
3. Assess affected data, funds, and organizations.
4. Notify the deployment owner and counsel.
5. Notify affected people and authorities where required.
6. Fix the root cause.
7. Add tests and update the threat model.
8. Publish an incident summary when appropriate.

Do not delete logs or audit records during an incident.

## 11. No certification claim

DCMS does not claim:

- OWASP ASVS certification;
- SOC 2, ISO 27001, PCI DSS, or any other certification;
- a completed penetration test;
- a completed independent security review;
- that any deployment is secure;
- that any legal or regulatory requirement is satisfied.

Any future claim must name the assessor, scope, date, and standard, and must be
supported by a report the organization can produce.

## 12. Contact placeholder

```
Security: [MAINTAINER SECURITY CONTACT - CONFIGURE]
Privacy:  [PRIVACY CONTACT - CONFIGURE]
Legal:    [LEGAL CONTACT - CONFIGURE]
```

Replace all placeholders before deployment. A deployment with placeholder
contacts is not ready for real data.
