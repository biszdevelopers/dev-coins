# Gap closure record

This file maps the previously recorded implementation gaps to their current
state. "Closed" means implemented and tested, or explicitly decided with the
residual risk recorded. External reviews and operator deployments are not
claimed as completed.

| Former gap | State | Evidence or decision |
|---|---|---|
| Project deadlines, notice periods, effective dates | Closed | Governance service and timer suite 5/5 |
| Two evaluator seats and approvals | Closed | Governance and smoke suites |
| Signed audit snapshots | Closed | Ed25519 snapshot service and verification |
| Full-chain audit verification | Closed | Cursor-based slice verification until the head |
| Global request rate limiting | Closed | 600 requests per minute per peer IP |
| Outbox producer and consumer | Closed | Audited events pushed to authorized WebSockets |
| File uploads | Closed | Chunked evidence suite 11/11 |
| Build Lab gameplay and authoring | Closed | Build Lab 10/10; authoring 8/8 |
| Atlas campaign and authoring | Closed | Atlas 10/10; authoring 7/7 |
| AI subsidy registry and settlement | Closed | AI subsidy suite 10/10 |
| Physical printing and fulfillment | Closed | Printing suite 7/7 |
| Evidence retention and collection | Closed | Retention suite 4/4 |
| Member content proposals | Closed | Proposal suite 4/4; accepted proposals open bounties |
| Print vendor handoff | Closed for the software surface | Batch CSV export, carrier, tracking, external reference |
| Integration test directory | Closed | `tests/integration/db_integrity_test.py` 7/7 |
| Load and soak baseline | Closed for the local baseline | 200 reads, concurrency 8, 0 errors, p95 24.92 ms |
| Backup restore drill | Closed | Restored database plus second server |
| Accessibility audit | Closed for automated coverage | axe-core WCAG A/AA scans pass |
| IE11 runtime | Decided | Not a supported target; ES5 output retained (ADR-012) |
| Database row-level security | Decided residual | Application-enforced organization scope (ADR-014) |
| Malware scanning | Closed as an adapter | Operator configures a scanner; otherwise quarantine (ADR-015) |
| High availability | Decided residual | Single primary for club scale; restore drill (ADR-013) |
| Vendor-specific print/carrier API | External | Requires a selected vendor and contract (ADR-016) |
| External index calibration | External | Requires trusted market observations |
| Community-run seasonal events | External content decision | Seasonal windows and objectives exist |
| Profile-picture moderation beyond evidence review | External policy decision | Verified, organization-visible evidence required |
| Abuse detection beyond four detectors | Scope decision | Additional categories rely on audit review |
| Manual assistive-technology review | External | Automated axe scan only |
| TSan result | Closed | 181 unit + 175 domain tests passed under WSL on 2026-12-10 |
| Service marketplace | Closed | Service suite 4/4; escrow and dispute resolution |
| Asset lifecycle | Closed | Asset lifecycle suite 5/5; custody and independent disposal |
| Sanction penalties | Closed | Penalty suite 3/3; schedule cap and refund |
| Deadline suspensions | Closed | Suspension suite 2/2; original and revised dates recorded |
| Demonstration and defence | Closed | Defence suite 4/4; schedule, questions, responses, score |
| Software verification records | Closed | Verification suite 2/2; manual and structured evidence |
| Light and dark themes | Closed | Automatic OS preference; axe scans pass in both |
| Native Linux and Windows release artifacts | Closed | GitHub Actions release workflow; `v0.4.2` Linux `tar.gz` and Windows `zip` assets and checksums verified |
| Dual PostgreSQL and SQLite backends | Closed | Both-engine schema generator, migration runners, repositories, in-transaction ledger assertion, and HTTP suites green on both engines |
| Admin control plane and feature flags | Closed | Overview, Features, Members, Settings, and Audit tabs; 22 module flags and maintenance mode enforced before routing |
| Repository extraction | Closed | 959 SQL call sites moved into 45 repositories and named query modules; zero raw SQL or driver row types in services or controllers |
| Manual server deployment runbook | Closed | Release install from shells, PostgreSQL and SQLite deployment, Linux and Windows service setup, TLS, upgrades, rollback, and backups documented |
| TLS and production deployment | External deployment gate | Release artifact and runbook available; no live production deployment exercised here |
| Independent security, privacy, legal, tax review | External | Required before a live deployment (ADR-017) |

The remaining items are operator, vendor, data, or third-party review gates.
They are not hidden product placeholders.
