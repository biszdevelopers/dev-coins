# DCMS - DevCoin Monetary System

**A self-hostable, double-entry educational economy with real monetary governance,
a continuous commodity market, and an audit trail you can verify.**

DCMS is Apache-2.0 software for running a small internal economy - starting with
a Developers' Club. It is deliberately not a points app, a cryptocurrency, or a
prototype. Every balance comes from a balanced journal, every issuance needs a
recorded DMC decision, every trade settles atomically, and every important
administrative action enters a hash-chained audit log.

<p align="center">
  <img src="docs/screenshots/dashboard.png" alt="DCMS member dashboard with wallet, transfer form, ledger activity, disclosures, and complaint form" width="900">
</p>

<p align="center">
  <a href="https://github.com/biszdevelopers/dev-coins/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/biszdevelopers/dev-coins/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://github.com/biszdevelopers/dev-coins/actions/workflows/security.yml"><img alt="Security" src="https://github.com/biszdevelopers/dev-coins/actions/workflows/security.yml/badge.svg"></a>
  <a href="https://biszdevelopers.github.io/dev-coins/"><img alt="Documentation" src="https://img.shields.io/badge/docs-online-2E8B57"></a>
  <a href="https://github.com/biszdevelopers/dev-coins/releases"><img alt="Release: 0.5.0" src="https://img.shields.io/badge/release-0.5.0-blue"></a>
  <a href="LICENSE"><img alt="License: Apache-2.0" src="https://img.shields.io/badge/license-Apache--2.0-blue"></a>
  <img alt="C++17" src="https://img.shields.io/badge/C%2B%2B-17-00599C">
  <img alt="Drogon" src="https://img.shields.io/badge/server-Drogon-2E8B57">
  <img alt="PostgreSQL" src="https://img.shields.io/badge/database-PostgreSQL-336791">
  <img alt="SQLite" src="https://img.shields.io/badge/database-SQLite-003B57">
  <img alt="TypeScript 5.9.3" src="https://img.shields.io/badge/frontend-TypeScript%205.9.3-3178C6">
  <img alt="ES5 output" src="https://img.shields.io/badge/output-ES5-orange">
</p>

**Documentation:** <https://biszdevelopers.github.io/dev-coins/>

**Status:** `0.5.0` pilot release. Features and API may change. Do not use
it with real money or real student data until the deployment gates in
[SECURITY_STATUS.md](SECURITY_STATUS.md) are closed for your environment.

**Jump to:** [Why](#why-this-exists) | [Screenshots](#screenshots) | [Features](#what-you-can-do) | [Architecture](#architecture) | [Verified](#verified-in-this-repository) | [Quick start](#quick-start) | [Repository map](#repository-map) | [Documentation](#documentation) | [Security](#security-and-legal-posture) | [Contributing](#contributing)

## Why this exists

Student clubs and classrooms hand out points with no accounting, no policy, and
no way to audit what happened. DCMS replaces that with a small monetary system
that is understandable by beginners and rigorous enough for an auditor:

- **Money is exact.** Every amount is an integer number of minor units
  (`1 DC = 100`). No floating-point balances.
- **XP has provenance.** Earned XP, deterministic-use XP, and verified
  experience are separate ledgers. Only earned XP can fund randomized pulls;
  purchased or sale-derived XP cannot loop back into pull eligibility.
- **The collectible economy is real.** Sixty-three ordinary cards across seven
  collections, published rarity probabilities, pity and featured guarantees,
  direct purchase, dismantling, crafting, customization, selection vouchers,
  weekly scratch cards, and a fee-bearing XP card market.
- **The ledger is authoritative.** Wallet balances are a trigger-maintained
  cache of double-entry postings. A transaction cannot commit unless its
  postings sum to zero.
- **Only the DMC can create or destroy DC.** Issuance and retirement execute
  only after recorded proposals, votes, quorum, and evaluator participation.
- **Markets are real.** A PostgreSQL or SQLite-backed continuous limit-order book with
  price-time priority, partial fills, escrowed DC, reserved holdings, and
  self-trade prevention. No invented volume, no market orders, no DC/USD pair.
- **Assets are traceable.** Acquisitions require an approved
  `ASSET_ACQUISITION` proposal, valuation evidence, a haircut, a physical
  movement, and exactly one matching DC issuance.
- **Separation of duties.** Bounty creators cannot claim their work, reviewers
  cannot review their own submissions, auction creators cannot bid, and DMC
  members cannot grant themselves DMC seats through the admin API.
- **The index cannot be faked.** DCPI is a category-balanced weighted median of
  settled trades with documented USD references. Insufficient data produces a
  visibly stale index with observation counts - not a made-up number.
- **Audit is tamper-evident.** Financial records are append-only, audit events
  are hash-chained per organization, and the verifier checks the genesis link,
  every sequence number, and the head hash over the full chain.

## Screenshots

Captured from the local development build using synthetic smoke-test data. The
documentation screenshot gallery covers every page, tab, and login state in
both light and dark modes; the images below are a selection.

| Member dashboard | Continuous market |
|---|---|
| ![Dashboard](docs/screenshots/dashboard.png) | ![Market](docs/screenshots/markets.png) |

| Archive and pulls | Wallet and XP conversion |
|---|---|
| ![Archive](docs/screenshots/archive.png) | ![Wallet](docs/screenshots/wallet.png) |

| Governance and voting | Assets and auctions |
|---|---|
| ![Governance](docs/screenshots/governance.png) | ![Assets](docs/screenshots/assets.png) |

| Index and reports | Security and privacy |
|---|---|
| ![Analytics](docs/screenshots/analytics.png) | ![Security](docs/screenshots/security.png) |

| Dark mode dashboard | Dark mode Archive |
|---|---|
| ![Dark dashboard](docs/screenshots/dark-dashboard.png) | ![Dark Archive](docs/screenshots/dark-archive.png) |

## What you can do

- Use the built-in member and staff guides (with screenshots and headless demo
  videos) at `/guide/` and the bundled reference docs at `/docs/`, or read the
  hosted documentation site. Administrators can reset a member's password to a
  one-time temporary password; the member chooses a new password at next
  sign-in. Stored passwords are never viewable.
- Switch between light and dark mode, or turn on Simple mode for larger text,
  fewer visible groups, plain-language labels, and step guidance without
  removing any feature. The grouped menu, Find search, in-app dialogs, and
  mobile row cards make every screen reachable without hunting through a wall
  of controls.
- Join an organization through a single-use invitation, receive the opening
  position, and recover a lost password or authenticator through an
  administrator-issued code.
- Administer the deployment from the browser admin dashboard: Overview,
  Features, Members, Settings, and Audit tabs; 22 module feature flags and
  maintenance mode enforced before routing (`403 FEATURE_DISABLED` and
  `503 SERVICE_UNAVAILABLE`); MFA step-up, reason recording, member search and
  role editing, and threshold/settings editing.
- Run the same server binary on PostgreSQL 18 or SQLite 3; choose the engine
  with `DCMS_DATABASE_URL` or `DCMS_DATABASE_PATH`, and apply that engine's
  migrations with `dcms-server --migrate`.
- Hold earned XP, deterministic-use XP, verified experience, Archive Fragments,
  and selection vouchers as separate resources with independent histories.
- Convert DC to deterministic-use XP at a managed, versioned rate with an
  explicit quote confirmation and no reverse conversion.
- Pull cards for a fixed 100 earned XP, inspect pity and featured guarantees,
  open five- and ten-pull batches, and receive a selection voucher every forty
  ordinary pulls.
- Buy ordinary cards deterministically, dismantle duplicates into fragments,
  craft chosen cards, customize treatments, and maintain a wishlist.
- Trade ordinary cards in a fixed-price XP market with offers, counteroffers,
  direct swaps, a 5% fee rounded up, and account-bound achievement cards.
- Earn one weekly scratch-card entitlement from accepted contributions and
  reveal committed outcomes with accessible alternatives.
- Play Build Lab scenarios solo, cooperatively, competitively, or in a sandbox;
  investigate components, repair defects, verify fixes, and view the replay.
- Follow the Atlas campaign through regions and chapters, complete verified
  scenarios and readings, submit educational challenges for review, and earn
  first-completion XP. Administrators can author new regions, chapters, and
  challenges with version history, seasonal windows, and explicit publication.
- Join community objectives that count verified bounty, Atlas, or Build Lab
  records and reward each contributor once when the collective threshold is
  reached.
- Publish a consent-controlled profile with verified level, selected mastery
  tracks, contribution history, favorite cards, achievements, and an optional
  reviewed profile picture.
- Propose original content with a license and attribution; an accepted proposal
  opens a content bounty in the marketplace.
- Configure an external evidence scanner, place retention holds, and let the
  garbage collector expire partial uploads and purge tombstones.
- Export a production batch as CSV and record carrier, tracking number, external
  reference, and shipment timestamp.
- Offer or order an educational or technical service with scope, deliverable,
  completion conditions, an attestation, DC escrow, delivery, completion,
  disputes, and independent release or refund.
- Record asset inspections, custody transfers, condition changes, damage, loss,
  depreciation, and reconciliation, with independent disposal authorization.
- Apply the ordinary sanction penalty schedule, settle deductions through the
  ledger, and refund an overturned appeal exactly once.
- Record organization, project, and individual deadline suspensions with the
  original and revised deadlines, reason, authorization, and announcement.
- Schedule a demonstration or defence, ask reviewer questions, record
  participant responses, decline, and record the understanding score.
- Record structured submission verification: manual tests, acceptance
  checklist, report evidence, source inspection, benchmarks, reproducibility,
  and isolated-execution status.
- Automatic light and dark themes following the operating-system preference,
  with the same square 2000s layout.
- Upload evidence in resumable chunks, keep it content-addressed and
  quarantined, associate it with submissions or claims, and release it through
  an audited review.
- Register official AI model prices, submit a usage claim against an accepted
  submission, and have a reviewer verify the cost, quality, comparator, and
  funding before settlement. A decided claim can be appealed, with an optional
  envelope-funded or clawback correction.
- Send DC to another member atomically, with idempotency protection.
- Claim educational bounties individually or as a team, agree allocation
  shares, submit milestone or final work, and receive an authorized split
  payment from an approved envelope.
- Propose issuance, retirement, or a term reward envelope with optional notice
  periods and future effective dates; vote as a DMC member; require evaluator
  participation; and let the governance worker close expired votes and execute
  due decisions.
- Trade standardized goods through a limit-order book with escrow and partial
  fills; inspect the book, trades, holdings, and your order history.
- Record a separate USD procurement budget, suppliers, approvals, receipts,
  and real inventory; accept member requests and sell actual club goods in the
  DC shop with reservations, delivery, cancellation, and disputes.
- Define physical print editions with the 63x88 mm, 3 mm bleed, portrait,
  300 DPI specification; pay in DC, authorize production, record batches and
  delivery, and handle reprints or refunds.
- Record a warning, restriction, or suspension with evidence, independent
  approval, a seven-day appeal window, and automatic expiry or reactivation.
- Acquire member assets for the club only through an approved
  `ASSET_ACQUISITION` proposal, with comparables, a haircut, and a physical
  inventory record.
- Auction unique club assets with escrowed bids, receipt confirmation, and a
  dispute/refund path.
- Compute and inspect the indicative purchasing-power index and DC-CPI.
- Audit supply, velocity, concentration, inventory coverage, and the full
  hash-chained event history.
- Run an isolated `GAME_SIMULATION` classroom with its own economy and visible
  simulation banner.
- Export your own data and file a deletion request without destroying records
  that must be retained.

## Economic safeguards

- **No cash rails.** No deposits, withdrawals, redemption, interest, dividends,
  or external investment returns. DC is not legal tender or a security.
- **The $500 procurement ceiling is a budget, not a reserve.** It limits initial
  USD inventory spending; it is not a supply cap or a promise of value.
- **No silent minting or burning.** Every issuance and retirement references an
  approved proposal and a ledger transaction.
- **Member balances are not confiscated.** Retirement operates on the treasury;
  member-level action would require a documented, reviewed process.
- **Transfers never change supply.** A transfer is a debit and a credit.
- **Escrow is a compensating account, not deletion.** Refunds and disputes are
  new balanced transactions that reference the original.
- **The index is indicative.** It is not an exchange rate, a redemption promise,
  or evidence that every DC can be converted to USD.

## Architecture

```mermaid
flowchart LR
  B["Browser<br/>TypeScript 5.9.3 -> ES5 IIFE<br/>XHR, no framework"] -->|"HTTPS / JSON"| R["Reverse proxy<br/>TLS, rate limits"]
  R --> W["Drogon HTTP server<br/>C++17"]
  W --> C["Controllers<br/>validation, auth, CSRF"]
  C --> A["Application services<br/>use cases and transactions"]
  A --> D["Domain<br/>ledger, voting, matching, index, valuation"]
  A --> I["Infrastructure<br/>database, repositories, libsodium, audit, config"]
  I --> P[("PostgreSQL 18 or SQLite 3<br/>authoritative record")]
  P --> L["Double-entry ledger"]
  P --> G["Governance and votes"]
  P --> M["Orders, trades, escrow"]
  P --> X["Audit hash chain"]
```

- **Modular monolith:** one deployable C++ process; clear layers; PostgreSQL 18
  or SQLite 3 is the system of record.
- **Concurrency:** every financial mutation is one database transaction. The
  exchange locks the market row, then resting orders, wallets, and holdings in a
  deterministic order. PostgreSQL uses row locks; SQLite serializes writers
  through its write lock.
- **Identity:** Argon2id password hashing (libsodium), server-side sessions,
  hashed session tokens, HttpOnly cookies, CSRF tokens, single-use TOTP MFA
  bound to the authenticated session for DMC actions, and login throttling.
- **Isolation:** every organization-owned row carries `organization_id`; live
  and simulation economies are separate organizations with explicit profiles.

## Verified in this repository

Local checks were run on Windows 11 with GCC 16.2.0, PostgreSQL 18, SQLite 3,
Node 24, pnpm 12, TypeScript 5.9.3, and headless Chromium. GitHub Actions repeats
the build, tests, sanitizers, static analysis, and documentation deploy on hosted
runners. See [TEST_RESULTS.md](TEST_RESULTS.md) for exact commands and
environment details.

| Check | Result |
|---|---|
| Dual database backends (PostgreSQL 18 and SQLite 3) | **same binary, generated schemas, both-engine HTTP suites** |
| CTest registrations (unit, domain, security, fuzz) | **359 passed** |
| Domain/security unit tests (GoogleTest) | **181 passed (includes XP, Archive, Build Lab, AI subsidy, and bounty allocation rules)** |
| Black-box API and security smoke suite | **23 passed** |
| Extended integration suite (MFA, revisions, teams, milestones, retirement, rejection, races, auction settlement/dispute, automatic auction close, verified index) | **12 passed** |
| XP, Archive, and card-market suite | **8 passed** |
| Build Lab engine and API suite | **10 passed** |
| Build Lab authoring suite | **8 passed** |
| AI subsidy suite | **10 passed** |
| Member lifecycle suite | **8 passed** |
| Atlas suite | **10 passed** |
| Atlas authoring suite | **7 passed** |
| Evidence suite | **11 passed** |
| Governance timer suite | **5 passed** |
| Treasury procurement and shop suite | **11 passed** |
| Print edition and fulfillment suite | **7 passed** |
| Sanctions suite | **5 passed** |
| Community objectives suite | **4 passed** |
| Profiles and mastery suite | **6 passed** |
| Abuse review suite | **4 passed** |
| Content proposals suite | **4 passed** |
| Evidence retention and scanner suite | **4 passed** |
| Database integrity suite | **7 passed** |
| Accessibility scans (axe-core, 5 Playwright tests, 50 light/dark page scans including every tab) | **passed** |
| Authenticated load test (200 requests, concurrency 8) | **0 errors, p95 24.92 ms** |
| Live restore drill (scratch database plus second server) | **passed** |
| TSan (WSL, 181 unit and 175 domain tests) | **passed** |
| Service marketplace suite | **4 passed** |
| Asset lifecycle suite | **5 passed** |
| Sanction penalties suite | **3 passed** |
| Deadline suspensions suite | **2 passed** |
| Defence suite | **4 passed** |
| Verification record suite | **2 passed** |
| Browser tests (Playwright, Chromium, accessibility, member flows, guide protection, theme/simple mode, Find, mobile at 320px and 375px, forced password change, bundled docs) | **23 passed** |
| Bundled guide and headless demo media | **24 public pages, 7 staff pages, 129 light/dark screenshots, 55 videos with captions and transcripts validated** |
| Fresh source clone and setup (`git clone`, `make setup`, `make doctor`, `pnpm build`) | **passed** |
| ES5 bundle parse and forbidden-runtime scan | **passed** |
| Economic simulator self-test (10 scenarios, deterministic) | **passed** |
| Ledger reconciliation after live API flows | **0 unbalanced transactions, 0 wallet-cache mismatches** |
| GitHub Actions (Linux, Windows, frontend, ASan/UBSan, clang-tidy, dependency audit, docs) | **all jobs passed** |
| GitHub Actions releases (`v0.5.0`) | **Release workflow verifies Linux tar.gz and Windows zip builds, tests, checksums, and publication** |

Not yet verified: actual IE11 runtime (the bundle is ES5-parse checked, but IE11
is retired and not available in this environment), independent penetration
testing, legal/tax review, and a production TLS deployment. Native Linux and
Windows release artifacts are published; this repository does not claim that
they have been deployed to a production server. These are real limitations, not
footnotes.

## Quick start

### Prerequisites

- Windows 11, Linux, or macOS.
- GCC/Clang with C++17, CMake 3.24+, Ninja.
- PostgreSQL 18 client and server binaries for the PostgreSQL path, or SQLite 3
  for the embedded single-node path. `initdb`, `pg_ctl`, and `psql` must be
  available for PostgreSQL; `make db-init` creates a project-local cluster with
  no Docker required. The SQLite path needs no database service.
- Node.js 20+ and pnpm 10+ for the ES5 frontend and documentation.
- GNU Make 4+ for the short commands (optional; every step has a CMake
  equivalent).
- On Windows, MSYS2 UCRT64 is the tested toolchain. Run `make` from the MSYS2
  UCRT64 shell.

### Choose a path

| Path | Use it for | Entry point |
|---|---|---|
| Source checkout | Development, review, tests, local demos | [Source checkout](docs/development/SOURCE_CHECKOUT.md) |
| GitHub Release | A server, pilot, or production installation | [Server deployment](docs/DEPLOYMENT.md) |

The source path compiles locally. The release path downloads a native Linux
`tar.gz` or Windows `zip` built and tested by GitHub Actions; it does not require
a compiler on the server.

### Clone the source or download a source archive

```bash
git clone https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
```

Without Git, download and extract a source archive from a shell:

```bash
curl -fL -o dcms-main.tar.gz \
  https://github.com/biszdevelopers/dev-coins/archive/refs/heads/main.tar.gz
tar -xzf dcms-main.tar.gz && cd dev-coins-main
```

For SSH, a release tag checkout, source zip/tar archives, update commands, and
clone troubleshooting, see [Source checkout](docs/development/SOURCE_CHECKOUT.md).

### Build and run

#### SQLite (no database service)

```bash
export DCMS_DATABASE_PATH="$PWD/runtime-data/dcms.db"
export DCMS_MFA_KEY="$(openssl rand -hex 32)"   # keep this value stable
make        # build the server, tests, and ES5 frontend assets
./build/dev/dcms-server --migrate
./build/dev/dcms-server --seed-dev
./build/dev/dcms-server
```

`make setup` also generates a persistent `DCMS_MFA_KEY` in `.env`; either use
that value or export the generated key above. `make` builds the ES5 frontend
assets the server needs when it starts.

The same binary also runs on PostgreSQL: set `DCMS_DATABASE_URL` instead of
`DCMS_DATABASE_PATH`. For containers, use `docker-compose.yml` (PostgreSQL) or
`docker-compose.sqlite.yml` (SQLite).

For the GitHub Actions build and downloadable Linux and Windows releases, see
[BUILDING.md](BUILDING.md).

```bash
make dev        # setup, local PostgreSQL, migrations, seed, build, and serve
```

Open <http://127.0.0.1:8080/>. The seed creates `alice` / `bob` / `admin` /
`evaluator1` / `evaluator2` with development passwords printed by `make seed`.
Change them before any shared deployment.

The individual steps are available when you want them:

```bash
make setup      # create .env, generate the database password and MFA key
make db-init    # create and start a local PostgreSQL cluster
make migrate    # apply the selected engine's migrations (PostgreSQL by default)
make seed       # development data only; refuses production
make run        # http://127.0.0.1:8080/
```

Or, if you prefer the Compose PostgreSQL service instead of a local cluster:

```bash
make setup
# Edit DCMS_DATABASE_URL in .env to use 127.0.0.1:55433 (the Compose host port)
make db-up
make migrate
make seed
make run
```

`make doctor` prints the toolchain, database reachability, and current schema
version without printing credentials. `make bootstrap` does everything `make
dev` does except start the server. See
[Configuration](docs/CONFIGURATION.md) for per-platform PostgreSQL installation
and every `.env` value.

`make` on its own builds the server, tests, and frontend assets. The equivalent
CMake flow is:

```bash
cmake --preset dev
cmake --build --preset dev --parallel
ctest --preset dev --output-on-failure
```

Open <http://127.0.0.1:8080/>. Development seed accounts are printed by
`make seed`; change their passwords before any shared deployment. The seed data
is for development only.

For a real deployment, do not seed and do not build on the server. Download a
native release from a shell, verify its checksum, and follow the server runbook.

Linux (`tar.gz`):

```bash
VERSION=v0.5.0
mkdir -p "/tmp/dcms-$VERSION" && cd "/tmp/dcms-$VERSION"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
tar -xzf dcms-linux-x86_64.tar.gz
```

```bash
# GitHub CLI or wget alternatives for the same assets:
gh release download v0.5.0 --repo biszdevelopers/dev-coins \
  --pattern 'dcms-linux-x86_64.tar.gz*' --dir "/tmp/dcms-v0.5.0"
wget -q https://github.com/biszdevelopers/dev-coins/releases/download/v0.5.0/dcms-linux-x86_64.tar.gz
```

Windows (`zip`, PowerShell):

```powershell
$Version = "v0.5.0"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip" -OutFile dcms-windows-x86_64.zip
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip.sha256" -OutFile dcms-windows-x86_64.zip.sha256
Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256
Expand-Archive -LiteralPath .\dcms-windows-x86_64.zip -DestinationPath C:\
C:\dcms-windows-x86_64\verify-runtime.cmd
```

Both archives contain migrations for both engines and the same
`dcms-server` binary. With SQLite, set `DCMS_DATABASE_PATH` and
`DCMS_MIGRATIONS_DIR` to `share/dcms/migrations-sqlite`; with PostgreSQL, set
`DCMS_DATABASE_URL` and point `DCMS_MIGRATIONS_DIR` at
`share/dcms/migrations-postgres`. The browser release page
<https://github.com/biszdevelopers/dev-coins/releases> also works.

- [Server deployment (Linux systemd and Windows service, PostgreSQL and SQLite)](docs/DEPLOYMENT.md)
- [Build and release pipeline](BUILDING.md)
- [First Run](docs/FIRST_RUN.md) for the first administrator, council seats,
  MFA, and member bootstrap

The Linux release install uses `/opt/dcms/current/bin/dcms-server` and a separate
schema-owner role for PostgreSQL migrations. The Windows archive extracts to a
directory such as `C:\dcms-windows-x86_64` and bundles its DLLs. The development
bootstrap commands in this section remain available for a local checkout; they
are not the production installation path.

### Configure

All runtime settings are environment variables. `.env.example` documents every
key, `make setup` generates the required secrets, and
[Configuration](docs/CONFIGURATION.md) is the complete reference: precedence,
required values, ports, Docker Compose, production systemd, TLS, and
troubleshooting.

### Run the API and browser checks

With the server running and a freshly seeded development database:

```bash
make smoke
make extended
make archive
make buildlab
make aisubsidy
make lifecycle
make atlas
make atlas-authoring
make evidence
make governance
make treasury
make printing
make sanctions
make community
make profiles
make abuse
make content-proposals
make evidence-retention
make db-integrity
make services
make asset-lifecycle
make penalties
make suspensions
make defence
make verification
make load
make restore-drill
make e2e
```

The black-box suites mutate the development database and are not idempotent;
reset and reseed before repeating them, and use a fresh seed for each
destructive suite when auditing.

### Ports and production

The listener is configured with `DCMS_LISTEN_ADDRESS` and `DCMS_LISTEN_PORT`.
Docker Compose maps `${DCMS_HOST_PORT}` on `${DCMS_APP_BIND_ADDRESS}` to the
container listener; nothing requires port 8080. For production, set
`DCMS_ENV=production` and `DCMS_COOKIE_SECURE=true`, terminate TLS at a trusted
reverse proxy, and set `DCMS_TRUST_PROXY=true` only when that proxy overwrites
`X-Forwarded-For`. The server refuses to start in production with insecure
cookies. See [Configuration](docs/CONFIGURATION.md) and
[Deployment](docs/DEPLOYMENT.md).

### Classroom mode

```bash
./build/dev/dcms-server --create-classroom classroom-one "Classroom One"
```

This creates a separate `GAME_SIMULATION` organization, a teacher account, a
student account, fictional inventory, and simulated genesis balances. Sign in
with the classroom slug in the optional Organization field. Simulation records
are marked simulated and cannot touch the live organization.

## Repository map

```text
Makefile              Task runner: build, test, run, db, docs, package
CMakePresets.json     dev and release presets (Ninja)
apps/server/          Process entry point, migrations, seed, classroom CLI
server/domain/        Pure money, ledger, voting, matching, valuation, index,
                      XP policy, pull engine, and Archive economy logic
server/application/   Auth, accounts, governance, bounties, exchange, treasury,
                      index, reporting, privacy, XP, Archive, card market,
                      notifications
server/infrastructure Database engines, repositories, libsodium, config, audit, migrations
server/web/           Drogon controllers, auth/CSRF helpers, rate limiting
database/            Versioned PostgreSQL and SQLite migrations and integrity rules
frontend/             TypeScript 5.9.3 -> ES5, Rollup IIFE, plain CSS
tests/                GoogleTest domain/security tests, Playwright browser tests
simulations/          Deterministic ten-scenario economic simulator
scripts/              Smoke, extended, security, backup, SBOM, screenshot tools
docs/                 Markdown documentation source and VitePress site (.vitepress)
infrastructure/       Docker and self-hosting assets
```

## Documentation

- [Configuration and .env reference](docs/CONFIGURATION.md)
- [Membership, invitations, and recovery](docs/MEMBER_LIFECYCLE.md)
- [Monetary constitution](docs/economics/MONETARY_CONSTITUTION.md)
- [Economic model and index mathematics](docs/economics/ECONOMIC_MODEL.md)
- [Governance and voting rules](docs/governance/GOVERNANCE.md)
- [Archive and XP economy](docs/ARCHIVE.md)
- [Build Lab](docs/BUILD_LAB.md)
- [Atlas](docs/ATLAS.md)
- [Community objectives](docs/COMMUNITY.md)
- [Content proposals](docs/CONTENT_PROPOSALS.md)
- [Profiles and mastery](docs/PROFILES.md)
- [Deployment readiness](docs/operations/DEPLOYMENT_READINESS.md)
- [Server deployment runbook (Linux and Windows, PostgreSQL and SQLite)](docs/DEPLOYMENT.md)
- [Source checkout](docs/development/SOURCE_CHECKOUT.md)
- [Build and release pipeline](BUILDING.md)
- [Evidence](docs/EVIDENCE.md)
- [Treasury, procurement, and the shop](docs/TREASURY.md)
- [Physical printing and fulfillment](docs/PRINTING.md)
- [Service marketplace](docs/SERVICES.md)
- [Demonstrations and defences](docs/DEFENCES.md)
- [Software verification](docs/VERIFICATION.md)
- [Sanctions](docs/SANCTIONS.md)
- [AI subsidy](docs/AI_SUBSIDY.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [HTTP API](docs/API.md) and [OpenAPI](docs/api/openapi.yaml)
- [Threat model](docs/security/THREAT_MODEL.md)
- [Privacy and data protection](docs/privacy/DATA_PROTECTION.md)
- [Legal safeguards](docs/compliance/LEGAL_SAFEGUARDS.md)
- [Classroom mode](docs/classroom/CLASSROOM_MODE.md)
- [Development guide](docs/development/DEVELOPMENT.md)
- [Decisions](docs/development/DECISIONS.md), [known limitations](docs/development/KNOWN_LIMITATIONS.md), [gap closure](docs/development/GAP_CLOSURE.md), [next steps](docs/development/NEXT_STEPS.md)

The VitePress site is built by GitHub Actions and published at
<https://biszdevelopers.github.io/dev-coins/>, together with the public member
guide. Each server release also bundles the member guide at `/guide/` and the
reference documentation at `/docs/`; the staff-only admin guide is available at
`/guide/admin/` from the signed-in app and is never included in the public
documentation build. Build locally with:

```bash
make docs          # production build
make docs-dev      # live preview
pnpm build:docs    # bundle reference docs into frontend/public/docs
pnpm media:record  # regenerate headless guide demos (optional; media is bundled)
```

## Security and legal posture

DCMS targets OWASP ASVS 5.0 Level 2 as a verification baseline. It is not
certified. Before operating with real participants, personal data, or physical
assets:

1. Read [SECURITY.md](SECURITY.md) and the [threat model](docs/security/THREAT_MODEL.md).
2. Obtain an independent security review and run the security gates.
3. Obtain jurisdiction-specific legal, privacy, tax, and education review.
4. Use HTTPS, rotate the MFA key deliberately, and back up the database.

The audit hash chain is tamper-evident, not proof that a compromised database
can never be altered. Software alone does not establish legal or regulatory
compliance.

## Contributing

Contributions are welcome under the Developer Certificate of Origin. Read
[CONTRIBUTING.md](CONTRIBUTING.md) for coding standards, test requirements, and
the pull-request checklist. Security reports should follow
[SECURITY.md](SECURITY.md).

## License

Apache License 2.0. See [LICENSE](LICENSE).

DCMS is an educational economic system, not a financial product. Use it to teach
and to run a transparent club economy - not to promise returns.

