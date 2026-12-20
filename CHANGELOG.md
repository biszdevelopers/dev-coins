# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog, and this project adheres to Semantic
Versioning.

## [Unreleased]

### Added

- Nothing yet.

### Changed

- Nothing yet.

### Fixed

- Nothing yet.

### Security

- Nothing yet.

## [0.4.2] - 2026-12-20

### Added

- Add SQLite migrations `004_normalize_reference_timestamps.sql` and
  `005_wallet_balance_ledger_guard.sql` to normalize seeded UTC timestamps and
  block direct wallet balance updates outside the ledger trigger.
- Add database migration/transfer regression tests, the Dialect unit test, and
  a self-contained SQLite-backed Playwright browser server harness.

### Changed

- Production Compose defaults now use dedicated `DCMS_COMPOSE_*` overrides so
  copying `.env.example` cannot weaken container security; clear the unused
  engine variable, persist evidence on a volume, fix the PostgreSQL 18 data
  mount, and document first-administrator bootstrap and consistent ports.
- Browser tests start an isolated temporary SQLite server instead of reading
  `.env`, wait deterministically for rendered sections, and no longer flake on
  async accessibility scans.
- CI now fixes the ccache path, runs frontend lint/typecheck/ES5 checks, and
  validates both Compose files plus a Docker image build; Docs Pages
  deployments no longer cancel in-flight deploys or deploy non-main refs.

### Fixed

- Lock AI subsidy bounty cap checks, only recalculate unsettled AI claims on
  GET, make sanction approval independent and proposer-restricted, reactivate
  only overturned/expired suspensions, block service/treasury dispute
  self-resolution, restrict admin role grants to assignable roles, reject
  evidence self-review, include pending uploads in quotas, serialize Build Lab
  reward caps, validate deadline suspension references, return 409 for
  duplicate defences, and avoid orphaned audit snapshot anchors.
- Fix Atlas chapter XP double-award, scratch reveal timestamp and SQLite
  `OFFSET/LIMIT` query, evidence retention reset, archive storage of code-based
  foreign keys and polymorphic references in `transfer-db.py`, SQLite seeded
  timestamp offsets, PostgreSQL migration advisory lock ordering, SQLite epoch
  millisecond precision, and restore-drill SQLite directory creation.
- Fix frontend 401 session-expiry handling on wrong password/TOTP, the
  MFA-enabled Security page crash, favorite-card clearing on profile saves,
  logout redirect on failure, destructive realtime re-renders, feature-flag
  gaps, governance asset-acquisition proposals, shop/auction dispute
  resolution, card-market seller counter-offers, card swaps, printing
  shipment/export/admin order actions, date parsing, form validation, role
  gates, table CSS, notice styling, and tab/skip-link accessibility.
- Fix Compose deployment issues for PostgreSQL 18 volumes, SQLite backup
  tooling and quick-start ordering, root README startup prerequisites, release
  package simulator exclusion, Cloudflare analytics `connect-src`, and Docker
  build context hygiene; remove the accidentally committed empty SQLite file.
- Stop Cloudflare from injecting its per-request JS-detections inline script by
  sending `Cache-Control: no-transform` on static and API responses, removing
  the stale static CSP hash that caused console errors on every HTML page while
  keeping the Web Analytics beacon origin allowed without `unsafe-inline`.
- Version stylesheet and script URLs in both HTML pages with the package
  version so Cloudflare and browsers cannot keep serving stale CSS/JS after a
  deployment.
- Fail at server startup with a clear message when required frontend HTML or
  production CSS/JS assets are missing instead of silently serving an API-only
  deployment; API-only test jobs still run without built browser bundles.
- Fail at server startup on a legacy UUID-keyed schema even if only
  `audit_events.actor_member_id` remains UUID-typed.
- Restrict service order completion to the buyer and dispute resolution to
  disputed orders; transfer a bounty team's claimant to the successor when its
  leader leaves; commit `EXPIRED` before returning 409 for expired community
  objectives.
- Serialize last-administrator role changes on the organization row, budget
  approvals on the procurement category row, and re-check Build Lab turn
  deadlines under the row lock.
- Fix SQLite SQL translation for timestamp parameters, column interval
  arithmetic, audit snapshot intervals, floating-point VWAP, and text pair
  keys; backfill missing SQLite migration checksums.
- Add the SQLite evidence upload expiry repair and asset-owner update trigger
  migration so existing broken expiry defaults are recalculated from upload
  creation time.
- Require whole-DC amount parsing for service listings and content bounty
  rewards, fix repeated-action closure bugs, refresh stale listings and DC
  balances, sync MFA fields, format profile and archive values correctly, and
  expose the operations panels in the Administration page without duplicating
  them; make client validation reject amounts beyond safe integer precision.
- Build MinGW Debug configurations with `-Og` to avoid the MSYS2 winpthreads
  `std::shared_mutex` assertion failure during concurrent SQLite reads.
- Strictly reject malformed evidence chunk index headers instead of accepting
  a numeric prefix.
- Reject malformed `DCMS_AUDIT_SNAPSHOT_HOURS` values cleanly instead of
  aborting the snapshot scheduler loop.
- Include `login.html`, `login.js`, and `scripts/transfer-db.py` in release
  archive verification and contents, and include `content/` in the Docker
  runtime image.
- Legacy UUID-keyed database transfer now supports PostgreSQL and SQLite
  destinations, disables projection triggers during the copy to avoid
  double-counting XP, wallets, and other derived rows, rejects non-empty
  destinations, resets PostgreSQL identity sequences, and re-chains audit
  events for the new integer identities.
- The server refuses to start against a legacy UUID-keyed PostgreSQL schema
  with migration guidance instead of serving a deployment whose logins fail
  on audit inserts.

### Security

- Neutralize CSV formula injection in print batch exports, bound money
  arithmetic against overflow, sanitize download `Content-Disposition`
  headers, add verified-MFA gates on treasury mutations, equalize login Argon2
  timing, throttle logins per account including MFA prompts, validate
  production MFA keys, preserve TOTP replay state across recovery, fail closed
  when realtime liveness checks fail, and restrict verification record reads.

## [0.4.1] - 2026-12-19

### Changed

- Merged the VitePress documentation site into `docs/` so Markdown source and
  site configuration/theme share one directory: `docs/.vitepress/`, `docs/package.json`,
  `docs/pnpm-lock.yaml`, `docs/pnpm-workspace.yaml`, and `docs/README.md`.
  `docs/README.md` explains source browsing, local development, builds, and
  GitHub Pages deployment; the repository-facing README is excluded from the
  generated site pages.
- Moved documentation build, Makefile targets, CI, and GitHub Pages workflows
  to `docs/`, with no separate `docs-site/` directory.
- Grouped the documentation top navigation into Domain, Systems, Operations,
  and Development dropdowns; all pages remain reachable without changing the
  sidebar.

### Fixed

- Fixed documentation navigation overflowing the right edge of the viewport at
  desktop and tablet widths. The top menu now fits from 960px upward and uses
  hamburger navigation from 768px to 959px, lifting the VitePress breakpoint
  where the grouped menu would otherwise overflow.
- Kept every existing sidebar/page link unchanged while adding the previously
  sidebar-only Privacy, Compliance, and Classroom pages to the Operations menu.

## [0.4.0] - 2026-12-19

### Added

- Complete automatic dark mode across every page, state, tab, form, table,
  native control, disabled field, autofill state, selection, scrollbar, and
  progress/checkbox accent, with WCAG AA contrast verified on every page and tab.
- Full mobile optimization: 44px touch targets, 16px inputs to prevent iOS
  zoom, full-width login actions, horizontal table scrolling, stacked filters
  and wrapping rows, compact login spacing, and zero horizontal overflow at
  375px and 320px.
- Screenshot coverage for all 41 views in both light and dark modes (82 PNGs),
  including login and expired-session screens, every navigation page, every
  Archive, Build Lab, Treasury, Printing, and Admin tab, and a live Build Lab
  session; the documentation gallery groups all views and toggles light/dark.
- Expanded browser coverage to 13 Playwright tests and 50 axe-core page scans,
  including dark-surface assertions, every tab, 375px/320px overflow, CSP and
  cache headers, session expiry, logout, and login forms.

### Changed

- Static assets send `Cache-Control: no-cache` so updated CSS and JavaScript
  load immediately after deployment instead of stale cached versions.
- Admin audit payloads wrap cleanly without squeezing short columns.
- Input types use valid `number` and `date` controls with dark styling; disabled
  inputs are visually distinct; admin feature toggles and tabs carry proper
  accessible roles and labels.
- README, deployment, checkout, development, limitation, security, and
  verification documentation now describe the `0.4.0` release behavior.

### Fixed

- Fixed white login box and all remaining light surfaces in dark mode.
- Fixed CSS Grid, flex `gap`, and modern-selector dependencies so the IE11
  baseline remains structurally supported with ES5 output.
- Fixed mobile autofocus, invalid-credential/MFA focus handling, invalid login
  response handling, and expired-session logout redirect race.
- Fixed unstyled integer and date inputs, unlabeled admin feature checkboxes,
  and missing tablist/tab semantics in Admin, Treasury, and Printing.
- Refreshed all documentation screenshots and removed unused frontend code.

### Security

- Cloudflare Web Analytics and the reported inline script hash are allowed in
  both HTML meta CSP policies and both server CSP headers without
  `unsafe-inline`.

## [0.3.0] - 2026-12-18

### Added

- Dual database backends in one binary: PostgreSQL 18 through
  `DCMS_DATABASE_URL` or embedded SQLite 3 through `DCMS_DATABASE_PATH`, with
  WAL mode, `synchronous=FULL` by default (`DCMS_SQLITE_SYNCHRONOUS=NORMAL`
  opt-in), foreign keys, tuned reader connections, and a single writer.
- Per-engine generated schema and forward-only migrations in
  `database/migrations-postgres` and `database/migrations-sqlite`, plus a
  legacy UUID PostgreSQL to integer-keyed SQLite transfer tool
  (`scripts/transfer-db.py`) and a SQLite restore drill
  (`scripts/restore-drill.py`).
- Admin control plane in the existing ES5 frontend: Overview, Features,
  Members, Settings, and Audit tabs; 22 module feature flags plus maintenance
  mode; enforcement before routing (`403 FEATURE_DISABLED`, maintenance
  `503 SERVICE_UNAVAILABLE`); hidden disabled navigation; MFA step-up, reason
  recording, last-administrator protection, member search/filter/pagination,
  role editing, settings editor, and audit trail.
- Repository layer replacing service and controller SQL: all 959
  `execSqlSync` call sites moved into 45 repositories and named query modules,
  and a persistence-neutral `Rows`/`Row`/`Field` boundary that keeps Drogon
  row and result types out of `server/application` and `server/web`.
- Native Windows x86_64 release archive (`dcms-windows-x86_64.zip`) with the
  built frontend, both migration sets, content, bundled runtime DLLs,
  `BUILD-INFO.txt`, `RUNTIME-DEPENDENCIES.txt`, and `verify-runtime.cmd`.
- Updated Linux release packaging that ships both migration directories,
  documents PostgreSQL and SQLite setup, and publishes combined `SHA256SUMS`
  plus per-archive checksums.
- Shell-first documentation for cloning from HTTPS, SSH, or `gh`; downloading
  source and release archives with `curl`, `wget`, `gh`, and PowerShell; and
  deploying from either release on Linux or Windows with PostgreSQL 18 or
  SQLite 3.
- Performance benchmark harness (`scripts/bench.py`) and recorded dual-engine
  parity results.
- Dual-engine CI and release integration steps for PostgreSQL 18 and SQLite,
  browser suite parity, transaction/placeholder SQL audits, and Windows
  release verification.
- Source checkout guide covering HTTPS and SSH clone, release-tag checkout,
  source archives, local build/test/run commands, updates, and clone
  troubleshooting.
- Release download and setup quick start that connects the GitHub Release
  artifacts to the server runbook, including checksum verification.
- Source and feature audit dated 2026-12-11: a fresh clone, a disposable
  PostgreSQL 18 database, CTest 357/357, smoke 23/23, extended 12/12, every
  subsystem suite, the database integrity suite, and the release asset check.

### Changed

- Primary keys in the schema are integer identities, serialized as strings on
  the HTTP wire; polymorphic reference columns stay text on both engines.
- The ledger balance invariant is asserted inside the transaction on both
  engines because SQLite cannot defer that constraint to commit.
- Configuration, deployment, architecture, API, security, and development
  documentation now describe both engines, both release platforms, the admin
  control plane, and the completed repository extraction.
- Release workflows build and verify both Linux and Windows artifacts and
  publish them from the same `v*` tag.

### Fixed

- SQLite projection triggers, polymorphic reference bindings, and pagination
  integer bindings now work on both engines.
- `.env.example` no longer forces the obsolete single `database/migrations`
  path; migrations default by selected engine and release installs set the
  engine directory explicitly.
- Linux release checks and runtime manifests now reference the dual migration
  directories instead of the pre-SQLite layout.

### Security

- Repository extraction and the persistence-neutral row view were audited for
  raw SQL and client calls inside transactions; both audits pass with zero
  violations.
- Feature flags and maintenance mode are enforced server-side before route
  dispatch and recorded in the audit log with MFA step-up for privileged
  changes.

## [0.2.0] - 2026-12-10

### Added

- Native Linux release pipeline: GitHub Actions builds and tests a Release
  binary on Ubuntu 24.04, packages the frontend, migrations, and content, writes
  `BUILD-INFO.txt` and `RUNTIME-DEPENDENCIES.txt`, publishes SHA-256 checksums,
  and creates a GitHub Release for `v*` tags. The `v0.2.0` assets are published.
- Detailed server deployment runbook covering release verification, PostgreSQL
  18 roles and migrations, systemd, TLS reverse proxies, upgrades, rollback,
  backups, restore, monitoring, and troubleshooting.
- Release verification helpers: `verify-runtime.sh` in the archive and
  documented checks for `BUILD-INFO.txt`, the runtime manifest, and the
  checksum.
- Bounty teams: `max_team_size`, registration deadlines, leader/request/
  approval/withdrawal lifecycle, basis-point allocations with per-member
  consent, and equal-share defaults.
- Bounty milestones: up to twenty individually assessable stages with amounts,
  deliverables, acceptance criteria, and deadlines; milestone acceptance pays
  the milestone amount per team share and returns the bounty to work, while the
  final acceptance settles the remaining reward.
- Criterion-level rubric judging: review bodies accept `scores` objects or
  arrays, validate them against the bounty rubric, and compute the weighted
  `total_score`.
- `docs/BOUNTY_TEAMS.md` describing allocation, consent, and settlement rules.

### Changed

- Drogon's unused SQLite backend is disabled in the CMake configuration, so the
  Linux release does not link `libsqlite3` and the runtime manifest is smaller.
- Reward grants are now unique per submission and member so each active team
  member receives one grant.
- Any active team member may submit work; the claimant-only restriction is
  lifted for team bounties.
- Single-member bounties continue to fall back to the claimant receiving 10000
  basis points when no team rows exist.

## [0.2.0-alpha.1] - 2026-12-08

### Added

- XP provenance ledger with separate earned and deterministic-use balances,
  verified experience, managed DC-to-XP conversion, and recorded rate history.
- The Archive: seven collections, sixty-three distinct ordinary cards, seven
  commemorative editions, and twenty-five account-bound achievement cards with
  original procedural artwork and knowledge entries.
- Server-authoritative card pulls with cryptographic randomness, published
  rarity weights, pity counters, featured guarantees, five- and ten-pull
  batches, and idempotent replay.
- Selection vouchers every forty ordinary pulls, direct catalog purchases,
  duplicate dismantling, Archive Fragments, crafting, customization treatments,
  wishlists, and collection milestones.
- XP card market with fixed-price listings, buyer offers, seller
  counteroffers, direct swaps, account-bound trading rules, and a 5% fee
  rounded up.
- Weekly scratch-card entitlements with committed outcomes, XP, fragments,
  foil, decoration, and commemorative rewards.
- Achievement engine with automatic and evidence-based awards, achievement
  cards, and verified-level milestones.
- In-application notifications for contributions, pulls, sales, achievements,
  and conversions.
- Automatic contribution XP (3 XP per awarded DC) and verified experience on
  accepted bounty rewards.
- One-time genesis activation of 200 DC and 300 earned XP for newly created
  members, with a durable uniqueness record.
- Plain 2000s-style interface with square corners, bevel buttons, compact
  Arial text, square rarity tags, and reduced-motion support.
- `make dev` as the single-command setup and run path, plus a stronger
  `make doctor` that reports database reachability and schema version.
- Black-box `scripts/archive-test.py` covering XP, pulls, purchase,
  dismantling, market settlement, achievements, and notifications.
- Build Lab: twenty published scenarios, a server-authoritative deterministic
  engine, fifteen functional cards, deck builder, solo, cooperative,
  competitive, and sandbox sessions, ordered replays, and weekly-capped XP
  rewards.
- AI subsidy: a priced model registry, accepted-submission eligibility,
  idempotent usage claims, exact quality and cost ceilings, comparator
  recognition, envelope funding, settlement, automatic XP, and independent
  appeals with optional envelope-funded or clawback corrections.
- AI subsidy model price import through `--import-ai-prices` from a reviewed
  JSON file, with the administrator recorded as the actor.
- Invitation-based registration with single-use, hashed codes; administrator
  invitation listing and revocation; public invitation redemption.
- Account recovery with administrator-issued single-use codes, optional MFA
  clearing, password reset, session revocation, audit records, and notices.
- Web administration for invitations and recovery, plus redeeming either code
  from the sign-in page.
- Atlas campaign with three regions, six chapters, prerequisite unlocking,
  scenario- and challenge-gated completion, and exactly-once chapter XP.
- Atlas authoring with draft regions, chapters, and challenges, version history,
  publication gating, seasonal windows, read-only historical seasons, and cycle
  checks.
- Community objectives derived from accepted bounty contributions, accepted
  Atlas challenges, or completed Build Lab sessions, with live progress and one
  XP reward per contributor.
- Consent-controlled member profiles with biographies, verified profile
  pictures, selected mastery tracks, contribution portfolios, collection
  displays, achievements, and an opt-in verified-contribution leaderboard.
- Evidence-backed mastery across eleven tracks and five stages, awarded by an
  administrator with an audit record and member notification.
- Reviewable abuse signals for duplicate evidence hashes, circular member
  transfers, rapid card resales, and circular card trades, with an immutable
  review decision and a scheduler that does not duplicate flags.
- Member-initiated content proposals with license and attribution records;
  accepted proposals open a `MEMBER_CONTENT` bounty.
- Operator-configured evidence scanner adapter, retention holds, expiry, and
  tombstone garbage collection.
- Print production-batch CSV export plus carrier, tracking number, external
  reference, and shipment timestamps.
- Database-level integrity tests, axe-core accessibility scans, a measured
  authenticated load test, and a live restore drill.
- Service marketplace with attested listings, DC escrow, delivery, buyer
  completion, disputes, and independent release or refund.
- Asset lifecycle: inspections, custody transfers, condition changes, damage,
  loss, depreciation, reconciliation, and independent disposal.
- Sanction penalties with the ordinary schedule cap, ledger settlement, and
  appeal refunds.
- Organization, project, and individual deadline suspensions with original and
  revised deadlines, reasons, authorization, and announcements.
- Demonstration and defence scheduling with reviewer questions, participant
  responses, decline records, and understanding scores.
- Structured software verification records for manual tests, acceptance
  checklists, report evidence, source inspection, benchmarks, reproducibility,
  and isolated-execution status.
- Automatic light and dark themes following the operating-system preference.
- Atlas educational challenges with weighted rubrics, evidence submission,
  reviewer decisions, self-review prevention, and accepted-submission limits.
- Chunked evidence uploads with SHA-256 content addressing, quotas, allowed
  content types, quarantine, visibility, associations, authorized downloads,
  and audited review decisions.
- Governance notice periods, wall-clock voting deadlines, scheduled future
  effective dates, worker closure of expired proposals, and cancellation of
  scheduled proposals.
- Build Lab authoring with validated drafts, version history, publication
  control, sandbox previews, 25-action checkpoints, checkpoint-assisted replay,
  independent competitive player scores, and asynchronous turn deadlines.
- Treasury procurement with a separate $500 USD budget, suppliers, approval,
  ordering, receipts, actual-cost reconciliation, inventory creation, and
  member demand requests.
- Treasury Shop listings backed by real assets, DC reservations, delivery,
  cancellation, disputes, refunds, and ownership transfer.
- Two evaluator seats and two evaluator approvals for `MONETARY_POLICY` and
  `EXTRAORDINARY` proposals, exposed through the vote tally.
- Physical print editions with the 63x88 mm / 3 mm bleed / 300 DPI specification,
  explicit production activation, DC payment, treasury approval, batches,
  delivery, reprints, and defect refunds.
- Sanctions with warnings, restrictions, and suspensions, independent approval,
  appeals, automatic expiry, and session revocation for suspensions.
- `content/scenarios` loader with `--load-content` and `make content`.
- Black-box `scripts/buildlab-test.py` covering scenario start, investigation,
  repair, verification, idempotent replay, completion, replay, and state hiding.
- Black-box `scripts/ai-subsidy-test.py` covering funded fixture creation,
  model registration, submission acceptance, claim replay, duplicate usage,
  self-review rejection, approval, settlement, read-back, and appeals.
- Black-box `scripts/member-lifecycle-test.py` covering invitation
  registration, opening allocation, single-use codes, failed-registration
  rollback, revocation, token secrecy, authorization, and account recovery.
- Black-box `scripts/atlas-test.py` covering campaign overview, prerequisites,
  reading completion, scenario gating, challenge submission, self-review
  rejection, reviewer acceptance, chapter auto-completion, and duplicate
  submission rejection.
- Black-box `scripts/atlas-authoring-test.py` covering administrator-only
  authoring, drafts, publication gates, cycles, and version history.
- Black-box `scripts/evidence-test.py` covering chunked upload, hashing,
  quarantine, downloads, visibility, rejection reasons, deduplication,
  content-type checks, traversal rejection, and cancellation.
- Black-box `scripts/governance-timers-test.py` covering notice periods, voting
  deadlines, scheduler expiry, future effective dates, cancellation, and
  inconsistent windows.
- Black-box `scripts/buildlab-authoring-test.py` covering administrator-only
  authoring, validation, drafts, previews, publication, versions, and
  authorship.
- Black-box `scripts/treasury-test.py` covering the procurement budget,
  suppliers, approval limits, receipt reconciliation, member demand, real
  inventory, shop orders, delivery, cancellation, and dispute refunds.
- Black-box `scripts/printing-test.py` covering print editions, authorization,
  DC payment, production, delivery, reprint, cancellation, and pausing.
- Black-box `scripts/sanctions-test.py` covering authorization, proposal,
  approval, subject visibility, appeals, overturning, and expiry reactivation.
- Black-box `scripts/community-objectives-test.py` covering administrator-only
  creation, verified progress, one-time settlement, and cancellation.
- Black-box `scripts/profiles-test.py` covering privacy defaults, publication,
  consent flags, input validation, mastery awards, the leaderboard, and
  withdrawal.
- Black-box `scripts/abuse-flags-test.py` covering reviewer authorization,
  duplicate-evidence detection, scan deduplication, and immutable review
  decisions.
- Black-box `scripts/content-proposals-test.py` covering proposals, acceptance,
  bounty linkage, rejection, and self-review prevention.
- Black-box `scripts/evidence-retention-test.py` covering retention holds,
  tombstone purge, download denial, and the scanner adapter.
- `tests/integration/db_integrity_test.py` covering database constraints,
  triggers, append-only records, and cache reconciliation.
- Playwright axe-core scans, a measured load script, and a restore drill that
  starts a second server against a restored database.
- Black-box `scripts/services-test.py` covering listing attestation, escrow,
  delivery, completion, disputes, refunds, cancellation, and self-order
  prevention.
- Black-box `scripts/asset-lifecycle-test.py` covering inspections, custody,
  condition, depreciation, loss, reconciliation, and independent disposal.
- Black-box `scripts/penalties-test.py` covering the ordinary schedule cap,
  ledger deduction, and appeal refund.
- Black-box `scripts/deadline-suspensions-test.py` covering organization and
  individual extensions and authorization.
- Black-box `scripts/defence-test.py` covering scheduling, questions,
  responses, and understanding scores.
- Black-box `scripts/verification-test.py` covering manual verification records
  and reviewer-only writes.

### Changed

- Member creation through the web administration endpoint now grants the
  exactly-once opening position, matching the CLI, seed, and registration
  paths. Repeated activation and recovery attempts do not issue resources.
- `.env` line endings are normalized during `make setup` so shell recipes see
  exact values on Windows.
- Development seed now grants the revised 200 DC genesis allocation and 300
  earned XP per seeded member.
- The member navigation includes Wallet, Archive, and Notifications.
- Browser and screenshot checks traverse the new sections.

### Fixed

- XP, verified-experience, and fragment projections now accept negative deltas
  without violating non-negative constraints before the conflicting row is
  updated.
- Integer fragment writes use the correct PostgreSQL parameter width.

## [0.1.0-alpha.1] - 2026-12-01

This is the first public pre-release. It is alpha software: features and the
HTTP API may still change, and the gaps listed in
[docs/development/KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md)
are not closed. Do not use it with real money, real student data, or as a
production service.

### Added

- Initial documentation set: architecture, economic model, monetary
  constitution, governance, privacy and data protection, legal safeguards,
  threat model, classroom mode, development guide, decision records, known
  limitations, and next steps.
- C++17 CMake project with Drogon, PostgreSQL, OpenSSL, libsodium, and
  GoogleTest wiring.
- Server entry point with configuration loading, database initialization,
  static frontend serving, health route, migration command, and development
  seed.
- Domain and application source for money, ledger rules and posting, voting,
  valuation, matching, index math, audit chain writing and verification,
  authentication context, sessions, and Argon2id/TOTP helpers.
- PostgreSQL migrations 001 through 004, including the initial schema, role
  seed, bounty claim fields, and an opening-reference setting.
- TypeScript 5.9.3 frontend compiled to ES5 with Rollup, plus HTML and CSS.
- Operations scripts, Docker files, backup/restore helpers, and CI/security
  workflow definitions.
- GNU Make task runner and portable CMake presets for build, test, run,\n  database, documentation, and packaging workflows.

### Changed

- Nothing yet.

### Fixed

- Nothing yet.

### Removed

- Replaced the `dcms` and `dcms.ps1` task helpers with a GNU Makefile and
  portable CMake presets.

### Security

- Nothing yet. No security review has been completed.

