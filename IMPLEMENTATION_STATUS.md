# Implementation Status

As of 2026-12-18. This file maps the implemented phases to evidence and to the
work that remains. It is not a certification or a release approval. Exact test
commands and environment details are in [TEST_RESULTS.md](TEST_RESULTS.md);
security posture is in [SECURITY_STATUS.md](SECURITY_STATUS.md); remaining
limitations are in [docs/development/KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md).

Status labels:

- **Tested**: covered by a dated automated suite.
- **Implemented**: code is reachable, but the recorded suites do not cover the
  full workflow.
- **Partially tested**: covered for some paths, roles, or failure modes.
- **Not tested**: specified or implemented, with no dated result.
- **Deferred**: design only or intentionally out of the first version.

## 1. Phase summary

| Phase | Scope | Status | Evidence or next step |
|---|---|---|---|
| 0 | Repository, CMake, migrations, helper, docs, CI definitions | Tested for build and local setup | Dev build and migrations applied 2026-12-01 |
| 1 | Identity, sessions, CSRF, MFA, roles, login throttling | Tested | Smoke and extended suites; 176 unit/security cases |
| 2 | Wallets, transfers, double-entry ledger, escrow, idempotency | Tested | Smoke and extended suites; 0/0 reconciliation |
| 3 | Governance proposals, votes, thresholds, notice periods, deadlines, effective dates, issuance, retirement, envelopes | Tested | Smoke, extended, and governance timer suites; governance unit tests |
| 4 | Bounties, teams, allocations, milestones, rubric judging, submissions, reviews, revisions, reward grants | Tested for core flows | Smoke and extended suites cover single-member and team milestone flows |
| 5 | Assets, acquisitions, valuations, inventory | Tested | Smoke and extended suites; valuation unit tests |
| 6 | Exchange, orders, matching, holdings, reserved escrow | Tested | Smoke and extended suites, including double-spend race |
| 7 | Auctions, bids, escrow, settlement, disputes, receipt confirmation | Tested | Smoke and extended suites; close is manual |
| 8 | Index observations, DCPI, Fisher, VWAP, TWAP, Gini, HHI, coverage | Tested for unit math and verified path | Index unit tests and extended suite; no external calibration |
| 9 | Reports, supply reconciliation, public stats, audit verification | Tested | Smoke and extended suites; bounded scan |
| 10 | Privacy export, deletion request, disclosures, complaints | Tested | Smoke suite |
| 11 | Frontend login, invitations, recovery, MFA, password, privacy, disclosures, complaints, auctions, allocations | Tested | Playwright 7/7, desktop and 375px |
| 12 | Classroom mode and simulation isolation | Implemented; partially tested | CLI and seeded workflow; API organization scoping tested |
| 13 | Operations, backup, restore, deployment | Partially tested | Release artifact, deployment runbook, backup/restore drill; live TLS deployment remains an operator gate |
| 14 | Security assurance | Partially tested | Functional security tests; no independent review |
| 15 | XP provenance, Archive, card market, achievements, notifications | Tested for core flows | 357 CTest registrations; archive suite 8/8; browser 7/7 |
| 16 | Build Lab scenarios, engine, decks, sessions, replay, rewards, authoring, checkpoints, competitive scores, async turns | Tested | Build Lab suite 10/10; authoring suite 8/8; browser traversal |
| 17 | AI model pricing, usage claims, review, subsidy settlement, appeals | Tested | 357 CTest registrations; AI subsidy suite 10/10 |
| 18 | Invitation registration, opening allocation, recovery codes | Tested | Member lifecycle suite 8/8; browser 7/7 |
| 19 | Atlas regions, chapters, prerequisites, challenges, progress, authoring, seasons | Tested | Atlas suite 10/10; authoring 7/7; browser traversal |
| 20 | Evidence uploads, content addressing, quarantine, review | Tested | Evidence suite 11/11; browser traversal |
| 21 | Procurement budget, suppliers, receipts, inventory, Treasury Shop | Tested | Treasury suite 11/11; browser traversal |
| 22 | Print editions, production authorization, batches, delivery, reprints | Tested | Printing suite 7/7; browser traversal |
| 23 | Sanctions, suspensions, appeals, expiry | Tested | Sanctions suite 5/5; browser traversal |
| 24 | Community objectives from verified records | Tested | Community objectives suite 4/4 |
| 25 | Consent-controlled profiles, mastery stages, leaderboard | Tested | Profiles suite 6/6; browser traversal |
| 26 | Reviewable abuse signals | Tested | Abuse review suite 4/4 |
| 27 | Member-initiated content proposals and bounty creation | Tested | Content proposal suite 4/4 |
| 28 | Evidence scanner adapter, retention holds, and garbage collection | Tested | Retention suite 4/4 |
| 29 | Print batch export, carrier, and tracking fields | Tested | Printing suite 7/7 |
| 30 | Database integrity tests, accessibility scan, load, and live restore drill | Tested | DB integrity 7/7; axe pages pass; load and restore results recorded |
| 31 | Service marketplace with escrow and disputes | Tested | Service suite 4/4 |
| 32 | Asset lifecycle, custody, depreciation, and disposal | Tested | Asset lifecycle suite 5/5 |
| 33 | Sanction penalties and appeal refunds | Tested | Penalty suite 3/3 |
| 34 | Deadline suspensions and extensions | Tested | Suspension suite 2/2 |
| 35 | Demonstration and defence records | Tested | Defence suite 4/4 |
| 36 | Structured software verification records | Tested | Verification suite 2/2 |

## 2. Implemented

The items below are implemented and reachable. The 2026-12-01 suites cover the
main paths listed in [TEST_RESULTS.md](TEST_RESULTS.md); a bullet does not by
itself mean every endpoint, role, or failure mode was exercised.

### 2.1 Backend

- C++17, Drogon, PostgreSQL, CMake, Ninja, GCC 16.2.0, MSYS2 UCRT64.
- Drogon controllers auto-registered for:
  - auth: login, logout, current member, password change, MFA enroll, confirm,
    disable, invitation registration, account recovery;
  - accounts and ledger: wallets, wallet transactions, transfers, transaction
    detail;
  - governance: proposals, proposal detail, votes, cancel, thresholds;
  - bounties: listings, detail, claim, team roster, join requests, approvals,
    rejects, share allocation, consent, withdrawal, submissions with optional
    milestones, reviews with rubric scores, milestone settlement, rewards;
  - exchange: markets, book, trades, holdings, orders, cancel, treasury orders,
    allocations;
  - treasury: assets, acquisitions, asset detail, valuations, inventory,
    auctions, bids, close, confirm, dispute, resolve;
  - index: current, history, baskets, snapshots;
  - reports: supply, analytics, audit verification, public stats;
  - privacy: export, deletion request;
  - admin: members, invitations, recovery codes, disclosures, complaints,
    complaint resolution;
  - XP: balances, provenance history, conversion quote and execution, rate
    adjustment;
  - Archive: overview, collections, catalog, binder, pulls, direct purchase,
    dismantling, crafting, customization, vouchers, wishlists, scratch cards,
    achievements, collection milestones;
  - card market: listings, offers, counteroffers, direct swaps, sales;
  - notifications: list, mark read, mark all read.
- Auth and sessions: Argon2id password hashing, hashed session tokens,
  `HttpOnly` and `SameSite=Strict` cookies, CSRF tokens, session expiry,
  TOTP MFA using HMAC-SHA256, login throttling at 5 failures per 5 minutes per
  IP and username.
- Multi-organization login: duplicate usernames require `organization_slug`
  and otherwise return 409 `ORGANIZATION_REQUIRED`.
- Ledger: balanced double-entry transactions, control accounts, non-negative
  wallet trigger, append-only entries, deferred balance constraint, escrow,
  idempotency for retryable commands.
- Governance: proposal creation, notice periods, voting windows, quorum,
  evaluator participation, two-seat enforcement for constitutional categories,
  recusal-aware quorum, exact 2-of-3 at 6666 bps, atomic issuance and
  retirement, future effective dates, scheduled execution, worker closure of
  expired proposals, envelope consumption, cancellation, audit records.
- Bounty teams: leader/join/approval/leave, basis-point allocation with member
  consent, milestone definitions and settlements, per-member reward grants,
  criterion-level rubric scores.
- Exchange: limit orders, price-time priority, partial fills, resting-price
  execution, self-trade prevention, reserved holds, per-market locking.
- Treasury: asset acquisition, valuation, inventory, auction bids and escrow,
  manual close, settlement, dispute and refund, receipt confirmation.
- Treasury procurement: a separate USD planning budget, suppliers, proposal
  approval, ordering, receipt reconciliation, inventory creation, member
  demand, and cancellation.
- Treasury Shop: listings from real in-inventory assets, DC payment and
  reservation, delivery, ownership transfer, cancellation, disputes, and
  refunds.
- Printing: print-eligible card editions with validated production specs,
  explicit activation authorization, DC payment, treasury approval, batch and
  delivery states, reprints, and defect refunds.
- Sanctions: warning, restriction, and suspension records, independent approval,
  subject appeals, expiry, and automatic reactivation.
- Community objectives: collective goals over accepted bounty contributions,
  accepted Atlas challenges, or completed Build Lab sessions, with live progress,
  window expiry, cancellation, and one XP reward per contributor.
- Profiles: private-by-default publication, consent flags for contributions,
  collection, and achievements, verified profile pictures, selected mastery
  tracks, contribution portfolios, favorite cards, achievements, and an opt-in
  verified-contribution leaderboard.
- Mastery: eleven evidence-backed tracks with five stages, administrator awards
  under MFA, audit records, and member notifications.
- Abuse review: duplicate evidence hashes, circular transfers, and rapid card
  resales create reviewable flags; scans are deduplicated and decisions are
  immutable and audited.
- Content proposals: members submit original content with a license and
  attribution; reviewers accept or reject, and acceptance opens a
  `MEMBER_CONTENT` bounty in the marketplace.
- Evidence operations: an operator-configured scanner adapter records
  `PASSED`/`FAILED`, retention holds and expiry are recorded, and the garbage
  collector expires partial uploads and purges tombstoned objects.
- Print fulfillment: production-batch CSV export, carrier, tracking number,
  external reference, and shipment timestamps.
- Verification assets: database-level integrity tests, axe-core accessibility
  scans, a measured authenticated load test, and a restore drill that starts a
  second server against a restored database.
- Service marketplace: attested educational and technical listings, DC escrow,
  delivery, buyer completion, disputes, and independent release or refund.
- Asset lifecycle: inspections, custody transfers, condition changes, damage,
  loss, depreciation, reconciliation, and independent disposal authorization.
- Sanction penalties: schedule-capped DC deductions, treasury settlement,
  appeal refunds, and no negative balances.
- Deadline suspensions: organization, project, and individual extensions with
  original and revised deadlines, reasons, authorization, and announcements.
- Demonstrations and defences: scheduling within five days, reviewer questions,
  participant responses, decline, and understanding scores.
- Software verification records: manual tests, acceptance checklist, report
  evidence, source inspection, benchmarks, reproducibility, and isolated
  execution status.
- Index: observations, weighted median DCPI, Fisher, VWAP, TWAP, Gini, HHI,
  coverage, stale detection, snapshots.
- Audit: append-only events, per-organization hash chain, genesis anchor,
  sequence continuity, head hash comparison, bounded verification scan.
- Privacy and disclosures: export, deletion request record, disclosures,
  complaints, audit events.
- Classroom CLI: `dcms-server --create-classroom <slug> <name>` creates a
  `GAME_SIMULATION` organization, teacher and student accounts, simulated
  genesis balances, a fictional market, a simulation disclosure, and an audit
  event.
- XP and Archive: append-only XP events with earned/deterministic projections,
  verified experience, managed conversion with recorded rate history, 63
  ordinary cards and 7 collections, cryptographic pulls with pity and featured
  guarantees, vouchers, fragments, crafting, customization, collection
  milestones, 25 achievements, weekly scratch cards, and an XP card market with
  offers, counteroffers, swaps, and a rounded-up fee.
- Notifications for accepted contributions, pulls, sales, achievements,
  conversions, and genesis activation.
- Build Lab: twenty scenarios, a pure C++ engine with deterministic state and
  objective evaluation, fifteen functional cards, deck validation, solo and
  lobby-based multiplayer sessions, ordered actions, replay, hidden-defect
  filtering, validated administrator authoring, version history, draft sandbox
  previews, checkpoints, independent competitive scores, and weekly-capped
  rewards.
- AI subsidy: model registry, accepted-submission eligibility, claim quotes,
  comparator recognition, quality and cost ceilings, envelope settlement,
  automatic earned XP, and independent appeals with optional monetary
  corrections.
- Atlas: three regions, six chapters, prerequisite unlocking, scenario and
  challenge gating, exactly-once chapter XP, and reviewed educational
  challenges with weighted rubrics.
- Evidence: resumable chunked uploads, SHA-256 content-addressed objects,
  member and organization quotas, allowed content types, quarantine, visibility
  tiers, associations, authorized downloads, and audited review states.

### 2.2 Frontend

- TypeScript 5.9.3 compiled to ES5, Rollup IIFE bundle, no framework, XHR.
- `textContent` for untrusted text; no untrusted HTML.
- CSS is generated into `frontend/public/css` by the build.
- Login with optional multi-organization slug, MFA, invitation redemption,
  account recovery, password change, privacy export, deletion request,
  disclosures, complaints, auctions, and allocations.
- Administration page with member creation, invitation listing, invitation
  issuance and revocation, recovery-code issuance, disclosures, and complaints.
- Wallet page with XP provenance, verified level, conversion quote and
  confirmation, and XP history.
- Archive page with pulls, pity progress, binder, catalog filters, direct
  purchases, dismantling, crafting, customization, vouchers, wishlists, card
  market, scratch cards, and achievements.
- Build Lab page with scenario discovery, deck builder, session play, target
  selection, resources, objectives, replay, multiplayer lobby controls,
  competitive scores, and the administrator authoring workspace.
- AI subsidy page with model pricing, claim submission, quality scoring,
  comparator selection, eligibility, reviewer queue, settlement records, and
  the independent appeal workspace.
- Atlas page with campaign progress, chapter actions, knowledge entries,
  challenge evidence forms, rubrics, the reviewer queue, community objectives,
  seasonal history, and administrator authoring for regions, chapters, and
  challenges.
- Evidence page with chunked upload progress, association and visibility
  controls, download links, quarantine status, and the admin/auditor review
  queue.
- Notifications page with unread filtering and mark-read actions.
- Treasury page with the club shop, order history, member requests, budget,
  procurement, suppliers, and shop-listing administration.
- Printing page with active editions, delivery-address order entry, order
  history, defect reports, and the treasury production workspace.
- Plain 2000s-style light interface with square corners, bevel buttons,
  compact Arial text, square rarity tags, and reduced-motion behavior.
- Automatic dark theme using the operating-system color preference with the
  same square layout and checked contrast.
- Profile page with editable details, consent-controlled sections, verified
  picture selection, selected mastery tracks, public profile lookup, and the
  opt-in leaderboard.
- Simulation banner for `GAME_SIMULATION` organizations.
- Exchange and member views poll every 10 seconds.
- Playwright covers desktop and 375px layouts, logout, invitation and recovery
  form validation, and the evaluator workspace.

### 2.3 Operations and test assets

- GNU Make task runner and portable CMake presets for build, test, run,\n  database, documentation, and packaging workflows.
- Migration runner for `001` through `035`, including the security-hardening,
  Archive, Build Lab, AI subsidy, identity, Atlas, evidence, governance,
  treasury, printing, sanctions, community objective, profile, mastery,
  abuse-review, content-proposal, retention, and print-shipping migrations.
- Smoke and extended Python suites.
- GoogleTest unit and security suites.
- Deterministic simulator with 10 scenarios.
- Playwright browser tests.
- ES5 parse and forbidden-API guard.
- Backup, restore, secret-scan, SBOM, and license-inventory scripts.

## 3. Partial, not tested, and deferred

| Item | Status | Why it matters | Next step |
|---|---|---|---|
| Proposal deadlines, notice periods, future effective dates | Tested | `voting_starts_at`, `voting_ends_at`, `effective_at`, `SCHEDULED`, and the governance worker are implemented; five timer checks pass | Keep the worker in the deployment heartbeat |
| All-evaluators rule and two filled evaluator seats | Tested | Two active evaluator seats and two approvals are enforced for constitutional categories | Keep the seats filled in the deployment |
| Signed periodic audit snapshots | Implemented | Ed25519 snapshots are recorded and verified; an optional anchor file can be exported off-host | Keep the signing key and anchor outside the database host |
| Full-chain audit verification | Implemented | Verification checks a bounded slice and advances a cursor until the recorded head | Re-run until `chain_complete` is true |
| Global request rate limiting | Implemented | API requests are limited to 600 per minute per peer IP | Keep the proxy limit aligned |
| Durable or shared login throttle | Accepted residual | The in-process limiter resets on restart and is not shared | Move to a shared store if scaling out |
| WebSocket live updates | Implemented | The outbox worker pushes audited events; polling remains the fallback | Keep authorization-scoped events covered as new domains are added |
| Automatic auction close | Implemented | The scheduler closes expired auctions; the extended suite checks it | Monitor scheduler lag |
| Evidence uploads | Tested | Chunked uploads, quarantine, authorization, and review pass 11 checks | Configure a scanner for automated results |
| Build Lab gameplay | Tested | Scenario engine, cards, multiplayer, authoring, and checkpoints pass 10 + 8 checks | Keep content versions intact |
| Atlas campaigns and educational challenges | Tested | Campaign, challenges, authoring, seasonal history, and content proposals pass 10 + 7 + 4 checks | Community-run events remain a content decision |
| AI model-cost registry and subsidies | Tested | Registry, claims, review, settlement, and appeals pass 10 checks | Keep model prices administered |
| Physical card printing and fulfillment | Tested | Editions, authorization, payment, batches, delivery, refunds, export, and tracking pass 7 checks | Production stays disabled until authorized |
| Evidence retention and garbage collection | Tested | Retention holds, expiry, tombstone purge, and scanner adapter pass 4 checks | Keep the scanner configured in production |
| Database row-level security | Accepted residual | Organization scope is application-enforced and covered by cross-organization tests | Add RLS if the deployment becomes multi-tenant with untrusted database clients |
| Outbox producer and consumer | Implemented | Audited events are pushed to authorized WebSocket clients | Add new event types as domains grow |
| Integration test directory | Tested | `tests/integration/db_integrity_test.py` covers ledger, wallet, XP, evidence, and username constraints | Add more constraints as schemas change |
| Sanitizers, TSan, static analysis, dependency scans | Tested | ASan/UBSan and clang-tidy pass in CI; TSan passed 181 unit + 175 domain tests under WSL | Add a C++ advisory scanner |
| Load and soak test | Tested | 200 authenticated reads at concurrency 8: 744 req/s, p95 24.92 ms, 0 errors | Repeat at production topology |
| Backup restore drill | Passed | A scratch database was restored and a second server started against it with matching counts | Repeat against the production host |
| Linux and Windows release artifacts and GitHub Actions publication | Passed | `v0.4.0` Linux `tar.gz` and Windows `zip`: CTest 357/357, PostgreSQL 18 and SQLite integration tests, bundled DLLs, checksums and artifacts published | Repeat for each release tag |
| Dual PostgreSQL 18 and SQLite 3 backends | Passed | All HTTP suites green on SQLite; PostgreSQL smoke 23/23 and features 12/12; schema generator and migrations for both engines; transfer and restore drills | Repeat on deployment hardware before choosing an engine |
| Admin control plane and feature flags | Passed | Overview, Features, Members, Settings, Audit tabs; 22 module flags and maintenance mode; enforced before routing with MFA step-up and audit records | Review flags before production use |
| Repository extraction and row boundary | Passed | 959 SQL call sites in 45 repositories and query modules; zero raw SQL or Drogon row/result types in services and controllers; audits pass | Keep new SQL in repositories |
| TLS and production deployment | External gate | Release artifact and [Server deployment](docs/DEPLOYMENT.md) runbook available; live TLS deployment not exercised | Deploy and verify headers, cookies, redirects, and upload limits |
| High availability | Decided residual | Single primary for club scale (ADR-013); restore drill is the recovery path | Revisit if automatic failover becomes a requirement |
| IE11 runtime | Not tested | ES5 bundle is parse verified; IE11 is retired | Decide whether IE11 remains a target |
| Accessibility audit | Partially tested | Automated axe scans pass in light and dark themes; manual assistive-technology review not performed | Complete a manual review before a public deployment |
| Independent security review and penetration test | Not tested | Internal tests are not an adversarial assessment | Commission before live operation |
| Privacy, legal, and tax review | Not tested | Software cannot establish compliance | Obtain before real data or live use |
| External index calibration | Deferred | DCPI is model-based and thin-market sensitive | Compare against external data if available |
| VitePress documentation site | Implemented | Deployed to GitHub Pages; `docs/` remains canonical | Keep the site in sync with the Markdown sources |

## 4. Verification summary

The 2026-12-18 release verification, the 2026-12-14 dual-backend verification,
the 2026-12-11 source and feature audit, and the 2026-12-10 record cover:

- 357 CTest registrations, including money, ledger, market, index, governance,
  XP policy, pull engine, Archive economy, Build Lab rules, AI subsidy math,
  bounty team allocation, and the security suite.
- 23 of 23 API smoke and security checks.
- 12 of 12 extended integration checks.
- 5 of 5 governance timer checks.
- 8 of 8 XP, Archive, and card-market checks.
- 10 of 10 Build Lab engine, competitive scoring, async turns, and replay checks.
- 8 of 8 Build Lab authoring checks.
- 10 of 10 AI subsidy checks.
- 8 of 8 member lifecycle checks.
- 10 of 10 Atlas checks.
- 7 of 7 Atlas authoring checks.
- 11 of 11 evidence checks.
- 11 of 11 treasury procurement and shop checks.
- 7 of 7 printing checks.
- 5 of 5 sanction checks.
- 4 of 4 community objective checks.
- 6 of 6 profile and mastery checks.
- 4 of 4 abuse review checks.
- 4 of 4 content proposal checks.
- 4 of 4 service marketplace checks.
- 5 of 5 asset lifecycle checks.
- 3 of 3 sanction penalty checks.
- 2 of 2 deadline suspension checks.
- 4 of 4 defence checks.
- 2 of 2 verification record checks.
- 4 of 4 evidence retention and scanner checks.
- 7 of 7 database integrity checks.
- axe-core accessibility scans of the login page and member sections in light
  and dark themes.
- 200 authenticated reads at concurrency 8 with 0 errors and p95 24.92 ms.
- A restore drill that started a second server against the restored database.
- 5 of 5 member browser flows at desktop and 375px, including invitations,
  recovery, Wallet, Archive, Build Lab, Atlas, Evidence, AI subsidy, and
  Notifications.
- 3 axe-core accessibility scans (login, member sections, and dark theme).
- ES5 parse and forbidden-API scan.
- Zero unbalanced ledger transactions and zero wallet-cache mismatches after
  live flows.

The 2026-12-11 source and feature audit repeated CTest, smoke, extended, and
every subsystem suite against a disposable PostgreSQL 18 database with
migrations 001 through 042. All passed under the documented fresh-seed and
matching-environment conditions. The audit found no unimplemented software
feature from `PLAN.md`; the remaining gates are external or manual. Exact
commands and results are in [TEST_RESULTS.md](TEST_RESULTS.md#11-source-and-feature-audit-2026-12-11).

It covers the Linux and Windows Release builds, the published `v0.4.0`
artifacts, and both PostgreSQL 18 and SQLite 3 backends. It does not cover TSan
on Windows, a live TLS production deployment, IE11 runtime, a manual
assistive-technology review, or independent review. See
[TEST_RESULTS.md](TEST_RESULTS.md) for exact commands and
[docs/development/NEXT_STEPS.md](docs/development/NEXT_STEPS.md) for the
remaining gates.

## 5. Status of claims

- No certification, FTC approval, legal compliance, or guaranteed value is
  claimed.
- DCPI is an indicative index, not a conversion rate or a promise of value.
- Classroom balances are simulated and have no monetary value.
- The audit chain is tamper-evident, not tamper-proof.
- The system is not ready for public internet exposure or real financial data
  without the gates in [SECURITY_STATUS.md](SECURITY_STATUS.md).

## Related documents

- [Test results](TEST_RESULTS.md)
- [Security status](SECURITY_STATUS.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [Development](docs/development/DEVELOPMENT.md)
- [Known limitations](docs/development/KNOWN_LIMITATIONS.md)
- [Next steps](docs/development/NEXT_STEPS.md)


## Dual backend and admin control plane (2026-12-14)

| Item | Status | Evidence |
|---|---|---|
| PostgreSQL and SQLite from one binary | Tested | Smoke 23/23, feature 12/12, and every HTTP suite on SQLite; PostgreSQL smoke, features, and archive re-run |
| Integer identity keys with string wire ids | Tested | Both engines; existing frontend and API fixtures unchanged |
| Feature flags enforced before routing | Tested | Disabled module returns 403 from every handler; maintenance returns 503 |
| Admin overview, features, members, settings, audit | Tested | API suite 12/12 and Chromium render of every tab |
| Ledger balance assertion on SQLite | Tested | Archive and extended suites; deferred-constraint check skipped in the DB integrity suite by design |
| Reader-pool configuration and performance parity | Tested | `docs/operations/PERFORMANCE.md`; 97% of PostgreSQL reads at 32 clients, faster writes |
| Repository extraction away from raw SQL | Completed | 959 call sites moved into 45 repositories and named query modules; zero raw SQL or driver row types in services or controllers |