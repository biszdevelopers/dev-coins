# Test Results

Verification dates: 2026-12-10 for the original recorded suites, 2026-12-11 for
the source and feature audit, 2026-12-14 for the dual-backend verification,
2026-12-18 for the `v0.3.0` release packaging and documentation verification,
2026-12-19 for the dark-mode, mobile, login, CSP, and full screenshot coverage
pass, 2026-12-19 for the published `v0.4.0` release verification, and
2026-12-19 for the merged docs site and published `v0.4.1` release
verification, 2026-12-20 for the published `v0.4.2` release verification, and
2026-12-28 for the published `v0.5.0` release verification.
The results were recorded against the current working
tree after the security hardening in migration 007, the session-bound MFA
changes, the XP/Archive implementation in migrations 010-012, the Build Lab
tables, the AI subsidy tables in migration 015, and the member lifecycle tables
in migration 016.

Migration 007 and the session-bound MFA, proposal-backed acquisition, and separation-of-duties changes are included in this run.

This record reports what was run. It is not a certification, audit, or
penetration test. Checks that were not run are listed as not tested in
[KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md).

## Dual-backend verification (2026-12-14)

Branch `ai/sqlite-dual-engine`, both engines from the same binary:

| Check | SQLite | PostgreSQL |
|---|---|---|
| GoogleTest via CTest | 357 of 357 passed | 357 of 357 passed |
| API smoke and security | 23 of 23 passed | 23 of 23 passed |
| Feature flags and admin control plane | 12 of 12 passed | 12 of 12 passed |
| XP, Archive, and card market | 8 of 8 passed | 8 of 8 passed |
| Extended integration | 12 of 12 passed | recorded previously |
| Build Lab and authoring | 10 + 8 passed | recorded previously |
| AI subsidy, lifecycle, Atlas, authoring | 10 + 8 + 10 + 7 passed | recorded previously |
| Evidence, retention, treasury, printing | 11 + 4 + 11 + 7 passed | recorded previously |
| Sanctions, community, profiles, abuse | 5 + 4 + 6 + 4 passed | recorded previously |
| Content proposals, services, asset lifecycle | 4 + 4 + 5 passed | recorded previously |
| Penalties, deadline suspensions, defence, verification | 3 + 2 + 4 + 2 passed | recorded previously |
| Database integrity | 6 passed, 1 skipped | recorded previously |
| Admin page in Chromium | all tabs render, no console errors | not applicable |
| Repository extraction | 959 call sites in 45 repositories | same |
| Driver row types in services/controllers | zero | zero |
| Release benchmark, concurrency 8 | 1808 read / 380 write rps | 1294 read / 228 write rps |
| Release benchmark, concurrency 32 | 1969 read / 387 write rps | 2032 read / 218 write rps |

The skipped integrity check is the deferred ledger-balance constraint. SQLite
cannot defer a constraint to commit, so the ledger service asserts the same
invariant inside the transaction. The snapshot, negative-balance, immutability,
duplicate-username, and wallet-cache checks run on both engines.

## 1. Environment

| Item | Value |
|---|---|
| OS | Windows 11 |
| Compiler | GCC 16.2.0 |
| Build system | CMake with Ninja, MSYS2 UCRT64 |
| Database | PostgreSQL 18, local cluster |
| Node.js | 24 |
| pnpm | 12.14.0 |
| TypeScript | 5.9.3 |
| Rollup | 4.69.0 |
| Browser | Headless Chromium via Playwright 1.56.1 |
| Server | `dcms-server` on `http://127.0.0.1:8080` |
| Database URL | Development database from `.env` / `.local/pgdata` |

The suites mutate the development database. Reset and reseed before repeating
the API suites.

## 2. Summary

| Suite | Result | Command |
|---|---|---|
| C++ build | Passed | `cmake --build --preset dev` |
| Release build | Passed | `cmake --preset release && cmake --build --preset release` |
| GoogleTest via CTest | 357 of 357 registrations passed | `ctest --preset dev --output-on-failure` |
| GoogleTest, `dcms-tests` | 181 cases passed | `.build\dev\dcms-tests.exe` |
| GoogleTest, `dcms-domain-tests` | 175 cases passed | `.build\dev\dcms-domain-tests.exe` |
| API smoke and security | 23 of 23 passed | `python scripts/smoke-test.py` |
| Extended integration | 12 of 12 passed | `python scripts/extended-test.py` |
| XP, Archive, and card market | 8 of 8 passed | `python scripts/archive-test.py` |
| Build Lab engine and API | 10 of 10 passed | `python scripts/buildlab-test.py` |
| Build Lab authoring | 8 of 8 passed | `python scripts/buildlab-authoring-test.py` |
| AI subsidy | 10 of 10 passed | `python scripts/ai-subsidy-test.py` |
| Member lifecycle | 8 of 8 passed | `python scripts/member-lifecycle-test.py` |
| Atlas campaign and challenges | 10 of 10 passed | `python scripts/atlas-test.py` |
| Atlas authoring | 7 of 7 passed | `python scripts/atlas-authoring-test.py` |
| Evidence uploads and review | 11 of 11 passed | `python scripts/evidence-test.py` |
| Treasury procurement and shop | 11 of 11 passed | `python scripts/treasury-test.py` |
| Print editions and fulfillment | 7 of 7 passed | `python scripts/printing-test.py` |
| Sanctions | 5 of 5 passed | `python scripts/sanctions-test.py` |
| Community objectives | 4 of 4 passed | `python scripts/community-objectives-test.py` |
| Profiles and mastery | 6 of 6 passed | `python scripts/profiles-test.py` |
| Abuse review | 4 of 4 passed | `python scripts/abuse-flags-test.py` |
| Content proposals | 4 of 4 passed | `python scripts/content-proposals-test.py` |
| Evidence retention and scanner | 4 of 4 passed | `python scripts/evidence-retention-test.py` |
| Database integrity | 7 of 7 passed | `python tests/integration/db_integrity_test.py` |
| Accessibility | 5 Playwright tests, 50 axe page scans passed in light and dark themes | `pnpm exec playwright test tests/browser/accessibility.spec.mjs` |
| Authenticated load | 0 errors, p95 24.92 ms | `python scripts/load-test.py --requests 200 --concurrency 8` |
| Restore drill | Passed | `python scripts/restore-drill.py` |
| TSan (WSL) | 181 unit + 175 domain passed | `build/tsan-linux` binaries, 2026-12-10 |
| Service marketplace | 4 of 4 passed | `python scripts/services-test.py` |
| Asset lifecycle | 5 of 5 passed | `python scripts/asset-lifecycle-test.py` |
| Sanction penalties | 3 of 3 passed | `python scripts/penalties-test.py` |
| Deadline suspensions | 2 of 2 passed | `python scripts/deadline-suspensions-test.py` |
| Bounty defences | 4 of 4 passed | `python scripts/defence-test.py` |
| Verification records | 2 of 2 passed | `python scripts/verification-test.py` |
| Browser tests | 13 of 13 Playwright tests passed | `pnpm exec playwright test tests/browser` |
| ES5 parse and forbidden-API scan | Passed | `pnpm build` or `pnpm check:es5` |
| Simulator self-test | 10 of 10 scenarios passed | `.build\dev\dcms-sim.exe --self-test` |
| Backup and restore | Passed against a scratch database | `pg_dump` + `pg_restore`; organization/member/ledger/audit counts matched |
| JavaScript dependency audit | No known vulnerabilities at high severity | `pnpm audit --audit-level high` |
| License inventory | Generated; system entries need manual review | `scripts/license-inventory.ps1` |
| GitHub Actions | All jobs passed | Runs [48535733144](https://github.com/biszdevelopers/dev-coins/actions/runs/48535733144), [48535732939](https://github.com/biszdevelopers/dev-coins/actions/runs/48535732939) |
| GitHub Actions release publication | `v0.4.2` Linux `tar.gz` and Windows `zip` build, package, and publish verified; `v0.4.1` historical | Release workflow run 50578032844; checksum files match release asset SHA-256 digests; v0.4.1 runtime artifacts verified previously |
| Ledger reconciliation | 0 unbalanced, 0 cache mismatches | Smoke suite supply report assertion |

The 357 CTest registrations are not 357 unique test definitions.
`dcms-domain-tests` recompiles 170 domain cases that are also present in
`dcms-tests`; `dcms-tests` adds the security cases. The 357th registration is
the money fuzz driver.

### 2.1 Published Linux release

The GitHub Actions release workflow built and published `v0.2.0` from commit
`48a4b92`:

- Target: Ubuntu 24.04, x86-64, glibc 2.39.
- Archive: `dcms-linux-x86_64.tar.gz` (3,803,546 bytes) and
  `dcms-linux-x86_64.tar.gz.sha256`.
- Contents: `bin/dcms-server`, 42 migrations, the built frontend, Build Lab
  content, `BUILD-INFO.txt`, `RUNTIME-DEPENDENCIES.txt`, and
  `verify-runtime.sh`.
- The downloaded archive passed `sha256sum -c`.
- The binary passed `--help` and `verify-runtime.sh` on a compatible Linux host.
- Drogon and trantor are static; SQLite is not linked. The runtime manifest
  lists the remaining system libraries.
- The binary was built against libpq 19 but uses only symbols present in the
  PostgreSQL 18 libpq 18.7 runtime.

The release ended at the GitHub Release. It was not installed on a production
server by the workflow; see [Server deployment](docs/DEPLOYMENT.md).

### 2.2 Published v0.3.0 dual-engine release (2026-12-18)

The Release workflow run
[50295839738](https://github.com/biszdevelopers/dev-coins/actions/runs/50295839738)
built native Linux and Windows artifacts from tag `v0.3.0` (commit `bd34236`)
and published:

- `dcms-linux-x86_64.tar.gz` (4,455,574 bytes) and
  `dcms-linux-x86_64.tar.gz.sha256`
- `dcms-windows-x86_64.zip` (10,252,122 bytes) and
  `dcms-windows-x86_64.zip.sha256`
- `SHA256SUMS` covering both archives

Both artifacts ship the same server binary (PostgreSQL 18 and SQLite 3
enabled), both migration directories under `share/dcms/`, the built ES5
frontend, content, `BUILD-INFO.txt`, and runtime metadata. The Windows archive
bundles all non-system DLLs in `bin/` and includes `verify-runtime.cmd`.
The published assets were downloaded from the GitHub Release and matched the
published SHA-256 checksums; the Windows release archive passed
`verify-runtime.cmd`, migrated and seeded SQLite, and passed smoke 23/23; the
Linux release archive passed `sha256sum -c` and `verify-runtime.sh` in WSL.

Local verification on 2026-12-18:

- CTest: 357/357 passed.
- SQLite `scripts/run_suite.py` matrix: smoke 23/23, features 12/12, archive
  8/8, extended 12/12, treasury 11/11, governance timers 5/5, Build Lab 10/10,
  Build Lab authoring 8/8, AI subsidy 10/10, member lifecycle 8/8, Atlas 10/10,
  Atlas authoring 7/7, evidence 11/11, printing 7/7, sanctions 5/5, community
  objectives 4/4, profiles 6/6, abuse flags 4/4, content proposals 4/4,
  evidence retention 4/4, services 4/4, asset lifecycle 5/5, penalties 3/3,
  deadline suspensions 2/2, defence 4/4, verification 2/2.
- Windows `dcms-windows-x86_64.zip` extracted with PowerShell, passed
  `verify-runtime.cmd` with only Windows system DLLs available, migrated and
  seeded SQLite, started the server, and passed smoke 23/23.
- Linux `dcms-linux-x86_64.tar.gz` built and packaged in WSL Ubuntu 24.04 with
  `scripts/package-release.sh`; checksum, `verify-runtime.sh`, archive
  integrity, SQLite migration/seed/start, and frontend serving verified.
- Frontend `pnpm run build` (TypeScript, Rollup ES5, forbidden-API check) and
  VitePress docs build passed.
- Manual Release workflow dispatch run
  [50294387601](https://github.com/biszdevelopers/dev-coins/actions/runs/50294387601)
  built and verified both platform packages before the release tag was pushed.

### 2.3 Dark-mode, mobile, login, CSP and screenshot coverage (2026-12-19)

Completed against the source tree built on Windows 11 with SQLite 3 test
databases:

- **Dark mode**: complete theme coverage for login, panels, tables, tabs,
  forms, archive stats/collections/cards/badges, voucher and pity panels,
  market/scratch/achievement/notification rows, alerts, disabled inputs, native
  controls (`color-scheme`, `accent-color`), autofill, selection, and scrollbars;
  no light surfaces remain on any scanned dark page or tab.
- **Mobile and IE11 baseline**: 44px touch targets, 16px inputs, full-width
  login actions, table horizontal scrolling, compact login spacing, stacked
  filters/rows, and zero horizontal overflow on login (light/dark) and every
  member page/tab at 375px, plus login and every dark member page at 320px.
  All CSS flex `gap:` and CSS Grid usage was removed; ES5 bundle checks pass.
- **Login and CSP**: Cloudflare Web Analytics origin and the reported inline
  script hash are allowed in both meta tags and both server CSP headers without
  `unsafe-inline`; static assets send `Cache-Control: no-cache` so updated CSS
  and JS load immediately. Fixed mobile autofocus, invalid-login/MFA focus,
  invalid response guard, expired-session logout race, invalid integer input
  types, missing date input styling, and unlabeled admin feature toggles.
- **Screenshots**: `scripts/capture-screenshots.mjs` captures 41 views per theme
  (82 PNGs): login/expired login; every member page; Archive Pull, Binder,
  Catalog, Card market, Scratch cards, Achievements; Build Lab Scenarios, My
  sessions, Deck builder, Author, live session; Treasury Shop, My orders,
  Requests, Budget, Procurement, Manage shop; Printing Editions, My print
  orders, Manage; Admin Overview, Features, Members, Settings, Audit. The
  documentation gallery has light/dark toggle and all images were refreshed.
- **Verification**: `pnpm build` (typecheck, Rollup ES5, forbidden-API scan),
  `pnpm lint` (0 warnings), `ctest` 357/357, SQLite smoke 23/23 and feature
  flags 12/12, Playwright 13/13 (50 axe page scans plus dark surface, mobile
  375px/320px overflow, CSP/cache, expiry notice, logout, and login-form
  checks), and VitePress docs build passed. Separate browser audits verified
  successful invitation registration, recovery reset, MFA login, and
  expired-session logout. Screenshots were regenerated from a seeded test
  database containing cards, achievements, notifications, services, bounties,
  assets, governance, and admin audit history; the docs gallery audit verified
  41 light and 41 dark images with no broken links or page errors.

Not verified in this pass: real IE11 runtime execution (construction and ES5
parse audit only) and live Cloudflare edge injection behavior.

### 2.4 Published v0.4.0 release (2026-12-19)

Pull request [#4](https://github.com/biszdevelopers/dev-coins/pull/4) merged the
conventional commits into `main` as
`42ded98006702d8c355470dcda519a42a174b08d`. The Release workflow run
[50447726297](https://github.com/biszdevelopers/dev-coins/actions/runs/50447726297)
built, tested, and published **DCMS v0.4.0** as the Latest GitHub Release at
<https://github.com/biszdevelopers/dev-coins/releases/tag/v0.4.0> with:

- `dcms-linux-x86_64.tar.gz` (4,457,663 bytes) and
  `dcms-linux-x86_64.tar.gz.sha256`
- `dcms-windows-x86_64.zip` (10,253,442 bytes) and
  `dcms-windows-x86_64.zip.sha256`
- `SHA256SUMS` covering both archives

The workflow passed both platform builds, CTest, PostgreSQL 18 and SQLite
integration suites, secret scans, packaging, metadata checks, and publication.
The published assets were downloaded and verified:

- `dcms-linux-x86_64.tar.gz`: SHA-256
  `566211a3402580b1332a889e6490f9ebb44e0281beecec28e85e4a2f3fa15c2e`
  matched both the `.sha256` file and `SHA256SUMS`; extraction and
  `verify-runtime.sh` passed in WSL Ubuntu.
- `dcms-windows-x86_64.zip`: SHA-256
  `5ee1c1b90ca660ff83f85e20d8909e22c573acbafa81097eb3a8d601366c46d9`
  matched both the `.sha256` file and `SHA256SUMS`; extraction and
  `verify-runtime.cmd` passed with bundled DLLs.
- The extracted Windows artifact migrated and seeded SQLite, served
  `/css/app.css` with `Cache-Control: no-cache` and the dark-mode media query,
  started successfully, and passed smoke 23/23.
- Release notes contain Linux and Windows shell download, checksum,
  verification, and dual-engine migration guidance for `v0.4.0`.

The `v0.4.0` tag points at merge commit `42ded98`; later documentation commits
on `main` record this verification without moving the release tag.

### 2.5 Published v0.4.1 release and merged docs site (2026-12-19)

- The documentation source and VitePress site were merged into one `docs/`
  directory (`b2bc66a`): Markdown pages, `docs/README.md`, screenshots,
  OpenAPI, `.vitepress/` config/theme, `package.json`, lockfile, and workspace
  policy now live together; `docs-site/` no longer exists. Makefile, CI, and
  GitHub Pages workflows point at `docs/`.
- Documentation navigation was grouped into six top-level items with dropdowns
  and a 768–959px hamburger fallback (`fd0f3f6`), eliminating horizontal
  overflow from 375px through 1920px.
- `chore(release): prepare v0.4.1` (`a024bc6`) bumped CMake, npm, vcpkg,
  OpenAPI, README, BUILDING, deployment, checkout, and release records to
  0.4.1 and added the 0.4.1 changelog.
- Release workflow run
  [50475098304](https://github.com/biszdevelopers/dev-coins/actions/runs/50475098304)
  succeeded and published **DCMS v0.4.1** as Latest at
  <https://github.com/biszdevelopers/dev-coins/releases/tag/v0.4.1> with:
  - `dcms-linux-x86_64.tar.gz` (4,457,656 bytes) and `.sha256`
  - `dcms-windows-x86_64.zip` (10,253,444 bytes) and `.sha256`
  - `SHA256SUMS`
- Downloaded checksum files match the release asset SHA-256 digests:
  Linux `1a20e81c80b89b43b1376eeff5ac41a7d4e5d3659eed1f2e62f8f0d18d7fd50b`,
  Windows `9f811453eceb4e3d2463845e6fb8f6d036284de5614ecf575721a454760edeed`.
- Documentation workflow runs `50474879259` (docs merge) and `50475086872`
  (release prep) both built and deployed successfully. Local builds from
  `docs/` pass, the 41 light/41 dark screenshot gallery audit passes with no
  broken images, and navigation audits pass from 375px through 1920px.

### 2.6 Published v0.4.2 release (2026-12-20)

- Commit `5cc2d7a` resolved the full parallel audit findings across API,
  database/migrations, frontend, security, deployment, CI, and documentation.
  Local verification passed: build, CTest 359/359, all 26 API suites, load and
  SQLite integrity checks, Playwright 13/13, `pnpm typecheck`, `pnpm lint`,
  `pnpm build`, and `pnpm check:es5`; transfer and SQLite migration regression
  tests passed. CI run `50574464709` succeeded on Linux GCC Release, Windows
  MSYS2 UCRT64, Frontend, Documentation, and the Docker image and Compose
  config job; Security run `50574464663` succeeded.
- `chore(release): prepare v0.4.2` (`1f69bd9`) bumped CMake, npm, vcpkg,
  OpenAPI, frontend asset version queries, README, BUILDING, deployment,
  checkout, and release records to 0.4.2 and added the 0.4.2 changelog.
- Release workflow run
  [50578032844](https://github.com/biszdevelopers/dev-coins/actions/runs/50578032844)
  succeeded and published **DCMS v0.4.2** as Latest at
  <https://github.com/biszdevelopers/dev-coins/releases/tag/v0.4.2> with:
  - `dcms-linux-x86_64.tar.gz` (4,544,870 bytes) and `.sha256`
  - `dcms-windows-x86_64.zip` (10,353,539 bytes) and `.sha256`
  - `SHA256SUMS`
- Downloaded checksum files match the release asset SHA-256 digests:
  Linux `b06c1f0fa05d39edb77e89f8a1fb918e911ce8dd872026f1985760ce09202d43`,
  Windows `920da58f7d48acde215f89e76816c6b7ac14b47d6369841967fa7bf6f6b11b88`.
- The Linux and Windows release jobs passed CTest 359/359, temporary
  PostgreSQL 18 and SQLite integration tests, secret scans, packaging,
  runtime verification, and metadata checks. Documentation workflow run
  `50578026617` built and deployed successfully.

### 2.7 Published v0.5.0 release (2026-12-28)

- Commit `dc00b54` (`feat(app): add approachable UX, bundled guides, and
  headless demos`) delivered the 0.5.0 feature release: grouped navigation and
  Find search, remembered light/dark and Simple mode, contextual guide links,
  shared in-app dialogs, responsive mobile row cards, plain-language labels,
  admin temporary-password reset with forced password change, migration
  `006_member_forced_password_change.sql`, the protected admin guide, the
  bundled member guide and reference docs, and headless screenshots and demo
  videos for every guide task.
- Local verification passed:
  - `pnpm lint`, `pnpm typecheck`, and `pnpm build` including strict
    `build-guide.mjs`, `check-guide.mjs --strict-media`, and the ES5 scan.
  - Guide validation: 24 public pages, 7 staff pages, 129 screenshot IDs with
    light/dark PNGs (258 files), and 55 demo videos with MP4/JPG/VTT/TXT
    companions (220 files); 5,868 guide assertions passed; media total about
    60 MB.
  - Browser tests (Playwright headless Chromium): **23 passed** — WCAG A/AA
    axe scans in light and dark, member navigation and mobile at 320px/375px,
    theme and Simple mode persistence, Find, guide/admin-guide protection and
    deep-link return after sign-in, temporary-password reset and forced change,
    bundled docs, CSP, and login/recovery forms.
  - CTest: **359/359 passed**. SQLite migrations `001`–`006`, recovery and
    admin-password-reset regressions passed. API suites run against fresh
    seeded databases: smoke 23, member lifecycle 8, features 12, admin password
    reset 8, printing 7, treasury 11, archive 8, Build Lab 10, Build Lab
    authoring 8, evidence 12, AI subsidy 12, Atlas 10, Atlas authoring 7,
    governance timers 5, services 5, asset lifecycle 5, profiles 6, community
    objectives 5, verification 2, deadline suspensions 3, defence 4, abuse
    flags 4, content proposals 4, evidence retention 4, sanctions/penalties 3,
    and database integrity 7 (1 documented skip) — **193 passed, 0 failed**.
  - VitePress docs build, bundled docs build with base `/docs/`, and Pages
    build with base `/dev-coins/` passed; the Pages artifact contains the public
    guide and no admin guide.
- GitHub Actions:
  - CI run [52226282275](https://github.com/biszdevelopers/dev-coins/actions/runs/52226282275)
    passed (Linux, Windows, frontend with strict guide/media build, docs, Docker
    image and Compose validation).
  - Documentation run
    [52226282250](https://github.com/biszdevelopers/dev-coins/actions/runs/52226282250)
    built and deployed the public docs and guide.
  - Security run
    [52226282162](https://github.com/biszdevelopers/dev-coins/actions/runs/52226282162)
    passed (ASan/UBSan, TSan, clang-tidy, dependency audit, SBOM, and secret
    scan).
  - Release run
    [52226290740](https://github.com/biszdevelopers/dev-coins/actions/runs/52226290740)
    succeeded and published **DCMS v0.5.0** as Latest at
    <https://github.com/biszdevelopers/dev-coins/releases/tag/v0.5.0> with:
    - `dcms-linux-x86_64.tar.gz` (65,287,702 bytes) and `.sha256`
    - `dcms-windows-x86_64.zip` (71,394,062 bytes) and `.sha256`
    - `SHA256SUMS`
  - Release asset SHA-256 digests:
    Linux `0f8d458e6ac605c2348872502ae6acaf8c3ba18baad35c9d3b52f5c7b2c13828`,
    Windows `0a8bc5b9d990c2d155559663181e9d2c86f472572a2cf7ee0f2e4f868fb0b01e`.
    The Linux and Windows release jobs passed CTest 359/359, temporary
    PostgreSQL 18 and SQLite integration tests, secret scans, guide/docs/admin
    guide packaging checks, runtime verification, and metadata checks.

## 3. Build

```powershell
cmake --preset dev
cmake --build --preset dev
```

Result: passed. The build produced `dcms-server`, `dcms-sim`, `dcms-tests`,
and `dcms-domain-tests`.

A release build passed locally. The GitHub Actions Linux Release job also built
the `v0.2.0` artifact on Ubuntu 24.04 with GCC 13, ran CTest, started a temporary
PostgreSQL 18 cluster, applied the migrations, seeded data, started the server,
ran the smoke suite, packaged the archive, and published it. The release asset
and checksum were downloaded and verified. AddressSanitizer,
UndefinedBehaviorSanitizer, clang-tidy, and ThreadSanitizer run in the Security
workflow; ThreadSanitizer also passed under WSL.

## 4. Unit and security tests

```powershell
ctest --preset dev --output-on-failure
```

Result: 357 of 357 CTest registrations passed. CTest discovered cases from both
GoogleTest executables plus the money fuzz driver.

Direct executable runs:

```powershell
.build\dev\dcms-tests.exe
.build\dev\dcms-domain-tests.exe
```

Results: 130 passed in `dcms-tests`; 125 passed in `dcms-domain-tests`.

Covered areas:

- Money parsing, formatting, overflow, and negative values.
- Double-entry ledger rules, balance checks, checked addition, and posting.
- Matching: price-time priority, partial fills, self-trade prevention, and
  invalid orders.
- Voting: quorum, recusal exclusion, weighted approval, and exact two-thirds.
- Valuation: haircut and issuance calculation.
- Weighted median and Fisher index calculations.
- Canonical JSON serialization and audit hash construction.
- Password hashing and verification.
- TOTP HMAC-SHA256 known vectors and adjacent time steps.
- Encryption helpers.

## 5. API smoke and security suite

Prerequisites: a freshly seeded development database and a running server.

```powershell
.build\dev\dcms-server.exe --seed-dev
.build\dev\dcms-server.exe
```

In another terminal:

```powershell
python scripts/smoke-test.py --base-url http://127.0.0.1:8080
```

Result: 23 of 23 checks passed on 2026-12-09.

Covered checks:

- Health endpoint and database reachability.
- Login, session cookie, and logout.
- CSRF enforcement on state-changing requests.
- SQL injection attempt on login.
- Wallet IDOR attempt.
- Transfer and idempotency behavior.
- DMC proposal with atomic issuance.
- Bounty lifecycle and envelope consumption.
- Market matching.
- Asset acquisition and issuance.
- Auction bids and escrow.
- Stale index behavior.
- Reports and authorization.
- Audit chain verification.
- Privacy export and deletion request.
- Admin member creation.
- Disclosures.
- Privilege escalation attempt.
- Stored XSS payload rendered as plain text.
- Oversized request rejection.
- Login throttling.
- Logout.

The smoke suite also asserts the supply report reconciliation fields:
`unbalanced_transactions == 0` and no wallet-cache mismatch. Both held after
the live flows.

## 6. Extended integration suite

Prerequisites are the same as the smoke suite. The suite imports the smoke
helpers and uses a fresh seeded database.

```powershell
python scripts/extended-test.py --base-url http://127.0.0.1:8080
```

Result: 12 of 12 checks passed on 2026-12-09.

Covered checks:

- Password change, session-bound MFA lifecycle, suspension, session revocation,
  and pseudonymization.
- Bounty revision and reward.
- Team join, approval, share change, consent gating, milestone split settlement, final settlement, and duplicate-payment rejection.
- Retirement with unanimous rejection.
- Exchange cancel and self-trade prevention.
- Treasury sell-order price floor, idempotency, and holdings allocation controls.
- Concurrent double-spend race.
- Auction settlement.
- Automatic auction close by the scheduler.
- Auction dispute and refund.
- Asset valuation.
- Verified index path with sufficient observations.

## 6.1 XP, Archive, and card-market suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/archive-test.py --base-url http://127.0.0.1:8080
```

Result: 8 of 8 checks passed on 2026-12-09.

Covered checks:

- XP and Archive overview with seven collections and at least sixty ordinary
  cards.
- Single pull, idempotent replay, and binder insertion.
- Invalid pull batch rejection.
- Direct catalog purchase and exact XP deduction.
- Duplicate dismantling into fragments.
- Achievement-card purchase rejection.
- Card-market sale with a rounded-up 5% fee and deterministic-use proceeds.
- Notifications and the automatic First Pull achievement.

## 6.2 Build Lab engine and API suite

Prerequisites are the same as the smoke suite, plus loaded scenarios.

```powershell
python scripts/buildlab-test.py --base-url http://127.0.0.1:8080
```

Result: 10 of 10 checks passed on 2026-12-09.

Covered checks:

- Twenty published scenarios and the fifteen-card functional library.
- Solo session start, hand size, action points, and hidden defect filtering.
- Investigation and defect discovery.
- Patch settlement and idempotent replay.
- Regression verification and turn advancement.
- Scenario completion, scoring, and ordered replay.
- Authoritative server state after completion.
- Rejection of actions after the session finishes.
- Independent competitive scores for both players.
- A stalled asynchronous turn advancing at its deadline.

## 6.2.1 Build Lab authoring suite

```powershell
python scripts/buildlab-authoring-test.py --base-url http://127.0.0.1:8080
```

Result: 8 of 8 checks passed on 2026-12-09.

Covered checks:

- Administrator-only authoring catalogue access.
- Invalid definition refusal.
- Draft creation without public visibility.
- Administrator sandbox preview of an unpublished draft.
- Publication and public visibility.
- Revision versioning and the return to draft state.
- Republication of the revised version.
- Version history and authorship in the catalogue.

## 6.3 AI subsidy suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/ai-subsidy-test.py --base-url http://127.0.0.1:8080
```

Result: 10 of 10 checks passed on 2026-12-09.

Covered checks:

- Test model price registration.
- Funding envelope discovery.
- Funded test bounty creation with an assigned reviewer.
- Bounty claim, submission, and reviewer acceptance.
- Claim submission and idempotent replay.
- Duplicate usage rejection.
- Self-review rejection.
- Review approval and settlement.
- XP issuance, ledger transaction creation, and read-back of the settled claim.
- Appeal opening, duplicate refusal, self-decision refusal, independent
  overturn, and positive envelope-funded correction.

## 6.4 Member lifecycle suite

Prerequisites are the same as the smoke suite. The suite enrols MFA for the
administrator when needed and stores the secret in `.local/smoke-secrets.json`.

```powershell
python scripts/member-lifecycle-test.py --base-url http://127.0.0.1:8080
```

Result: 8 of 8 checks passed on 2026-12-09.

Covered checks:

- Invitation registration, wallet creation, and the 200 DC / 300 earned XP
  opening position.
- Single use of an invitation code.
- Duplicate-username rollback without consuming the invitation.
- Revocation and refusal of revoked codes.
- Invitation listing without token disclosure.
- Administrator-only invitation issuance.
- Recovery resetting the password, clearing MFA, and revoking sessions.
- Single use of a recovery code.

## 6.5 Atlas campaign and challenge suite

Prerequisites are the same as the smoke suite, plus loaded scenarios.

```powershell
python scripts/atlas-test.py --base-url http://127.0.0.1:8080
```

Result: 10 of 10 checks passed on 2026-12-09.

Covered checks:

- Region, chapter, and prerequisite overview.
- Reading chapter completion and exactly-once XP.
- Scenario-gated chapter refusal before a verified Build Lab result.
- Linked scenario completion unlocking the chapter.
- Challenge evidence submission.
- Self-review rejection.
- Reviewer acceptance, rubric score, and challenge XP.
- Automatic challenge chapter completion and next-chapter unlock.
- Refusal of a second submission after acceptance.
- Reviewer queue visibility.

## 6.5.1 Atlas authoring suite

```powershell
python scripts/atlas-authoring-test.py --base-url http://127.0.0.1:8080
```

Result: 7 of 7 checks passed on 2026-12-09.

Covered checks:

- Administrator-only authoring access.
- Private draft regions.
- Region publication required before chapter publication.
- Future seasons hidden until their window opens.
- Publication of the region, challenge, and chapter.
- Version history and state in the authoring catalogue.
- Prerequisite cycle refusal.

## 6.6 Evidence suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/evidence-test.py --base-url http://127.0.0.1:8080
```

Result: 11 of 11 checks passed on 2026-12-09.

Covered checks:

- Chunked upload, SHA-256, size recording, and quarantine.
- Owner download and byte preservation.
- Private evidence refusal for unrelated members and anonymous clients.
- Admin-only verification.
- Continued private restriction after verification.
- Reviewer visibility for verified reviewer-only evidence.
- Rejection reason requirement and storage.
- Duplicate-content deduplication with independent metadata.
- Unsupported content-type refusal.
- Path traversal filename refusal.
- Upload cancellation.

## 6.7 Governance timer suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/governance-timers-test.py --base-url http://127.0.0.1:8080
```

Result: 5 of 5 checks passed on 2026-12-09.

Covered checks:

- A future notice period blocks early votes.
- A vote after the deadline is refused.
- The scheduler rejects an expired proposal with a recorded note.
- A future effective date delays issuance until the worker executes it.
- A scheduled proposal can be cancelled before execution.
- Inconsistent voting windows are refused.

## 6.8 Treasury procurement and shop suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/treasury-test.py --base-url http://127.0.0.1:8080
```

Result: 11 of 11 checks passed on 2026-12-09.

Covered checks:

- The $500 category budget and its initial availability.
- Supplier recording.
- Procurement proposal creation.
- Category budget enforcement at approval.
- Approval, ordering, and receipt with actual-cost reconciliation.
- Member demand requests and treasury decisions.
- Shop listings restricted to real in-inventory assets.
- DC payment and stock reservation.
- Delivery confirmation and inventory release.
- Cancellation with refund.
- Dispute resolution with refund.

## 6.9 Printing suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/printing-test.py --base-url http://127.0.0.1:8080
```

Result: 7 of 7 checks passed on 2026-12-09.

Covered checks:

- Print-eligible card lookup.
- Administrator-only draft edition creation.
- Activation with a recorded authorization reference.
- DC payment, treasury approval, batch, ready, and delivery.
- Defect report and authorized reprint.
- Buyer cancellation and refund.
- Paused editions refusing new orders.

## 6.10 Sanctions suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/sanctions-test.py --base-url http://127.0.0.1:8080
```

Result: 5 of 5 checks passed on 2026-12-09.

Covered checks:

- Reviewer-only proposal authorization.
- Proposal with evidence and duplicate-active refusal.
- Administrator approval with MFA.
- Subject visibility and independent appeal.
- Suspension session revocation, expiry, and reactivation.

## 6.11 Community objectives suite

Prerequisites are the same as the smoke suite, and the Build Lab content must
be loaded.

```powershell
python scripts/community-objectives-test.py --base-url http://127.0.0.1:8080
```

Result: 4 of 4 checks passed on 2026-12-09.

Covered checks:

- Administrator-only creation and XP-schedule validation.
- Verified Build Lab completion driving collective progress.
- One-time settlement and participant XP award.
- Unreached objective cancellation without payment.

## 6.12 Profiles and mastery suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/profiles-test.py --base-url http://127.0.0.1:8080
```

Result: 6 of 6 checks passed on 2026-12-09.

Covered checks:

- Private-by-default profiles and hidden details.
- Published consent-controlled sections.
- Avatar, favorite-card, and mastery-track validation.
- Administrator-only evidence-backed mastery awards.
- Opt-in verified-contribution leaderboard.
- Publication withdrawal.

## 6.13 Abuse review suite

Prerequisites are the same as the smoke suite.

```powershell
python scripts/abuse-flags-test.py --base-url http://127.0.0.1:8080
```

Result: 4 of 4 checks passed on 2026-12-09.

Covered checks:

- Reviewer-only queue and scan authorization.
- Duplicate evidence hash detection.
- Repeated scan deduplication.
- Review-note validation, immutable decisions, and actor recording.

## 6.14 Content proposals suite

Result: 4 of 4 checks passed on 2026-12-09.

Covered checks:

- Member proposal creation with license and attribution.
- Acceptance opening a `MEMBER_CONTENT` bounty.
- Rejection without a bounty.
- Self-review prevention.

## 6.15 Evidence retention and scanner suite

Result: 4 of 4 checks passed on 2026-12-09.

Covered checks:

- Retention changes are administrator-only.
- Legal holds survive garbage collection.
- Expired evidence is tombstoned and no longer downloadable.
- The configured scanner adapter records a pass.

## 6.16 Database integrity suite

Result: 7 of 7 checks passed on 2026-12-09.

Covered checks:

- Committed ledger transactions are balanced.
- Unbalanced transactions and negative wallets are rejected.
- XP events and evidence hashes are immutable.
- Case-insensitive usernames are unique.
- Wallet caches reconcile with ledger entries.

## 6.17 Accessibility, load, and restore

- axe-core WCAG 2.0/2.1 A and AA scans pass on the login page and the member
  sections.
- The authenticated load test (`/wallets`, 200 requests, concurrency 8) recorded
  0 errors, 744 req/s, p50 5.78 ms, p95 24.92 ms, and max 68.13 ms.
- The restore drill restored a dump into a scratch database, started a second
  server against it on port 18081, and matched rows for members, ledger entries,
  evidence items, and audit events.

## 6.18 Service marketplace suite

Result: 4 of 4 checks passed on 2026-12-10.

Covered checks:

- Attested listing creation.
- Escrow hold, delivery, and buyer completion.
- Dispute and independent refund.
- Cancellation and self-order guardrails.

## 6.19 Asset lifecycle suite

Result: 5 of 5 checks passed on 2026-12-10.

Covered checks:

- Second administrator bootstrap for independent disposal approval.
- Asset registration and detail values.
- Inspection, custody, condition, depreciation, loss, and reconciliation events.
- Independent approval marks the asset disposed.
- Rejection leaves the asset in inventory.

## 6.20 Sanction penalty suite

Result: 3 of 3 checks passed on 2026-12-10.

Covered checks:

- Prior established violations are counted.
- A third violation rejects a penalty above 30 DC and accepts 30 DC.
- An overturned appeal refunds the penalty exactly once.

## 6.21 Deadline suspension suite

Result: 2 of 2 checks passed on 2026-12-10.

Covered checks:

- Administrator-only organization-wide suspension and inverted-date rejection.
- Individual extension with the affected member recorded and visible.

## 6.22 Defence suite

Result: 4 of 4 checks passed on 2026-12-10.

Covered checks:

- Submission preparation and reviewer-only scheduling.
- Five-day scheduling window.
- Reviewer questions, participant responses, and non-participant rejection.
- One understanding score per completed defence.

## 6.23 Verification record suite

Result: 2 of 2 checks passed on 2026-12-10.

Covered checks:

- An empty record returns null.
- Reviewer-only save, field persistence, and participant read-back.

## 7. Browser and frontend checks

Build the frontend and run the browser suite:

```powershell
pnpm build
pnpm test:browser
```

`pnpm build` runs:

```powershell
pnpm typecheck
pnpm build:ts
pnpm bundle
pnpm copy:css
pnpm check:es5
```

Result: passed. TypeScript compiles to ES5, Rollup emits an IIFE bundle, CSS is
copied to `frontend/public/css`, and the ES5 check parses the bundle and rejects
forbidden runtime APIs.

Playwright result: 5 of 5 passed in headless Chromium on 2026-12-09.

Covered tests:

- Member signs in and traverses every member section, including Wallet,
  Archive, Build Lab, Atlas, Evidence, Treasury, and Notifications.
- Member screens remain usable at a 375px viewport, including the Archive.
- Logout clears the browser session.
- Sign-in page invitation and recovery forms validate their codes.
- Evaluator opens the review workspace.

The browser suite uses the seeded accounts and the MFA secrets written to
`.local/smoke-secrets.json` by the smoke suite. IE11 was not tested. The ES5
parse result is not an IE11 runtime result.

## 8. Simulator

```powershell
.build\dev\dcms-sim.exe --self-test
```

Result: 10 of 10 scenarios passed. Re-running with the same seed produced
identical reports. The reports are written under `simulations/reports`.

## 9. Ledger reconciliation

After the live API flows, the supply report returned:

- 0 unbalanced ledger transactions.
- 0 wallet-cache mismatches.

The smoke suite asserts these fields. This is a reconciliation check against
the development database used for the run, not a proof for all possible
histories.

## 10. Not tested

The following were not run or not recorded:

- C++ and container dependency vulnerability scanning (the JavaScript
  `pnpm audit` and the license/SBOM jobs run in CI and pass).
- License review of system/C++ dependencies (inventory generated, manual review
  pending).
- Coverage-guided fuzzing; a deterministic 200,000-input money-parser property
  driver is included and passes.
- A long-duration soak test beyond the 200-request authenticated load baseline.
- Docker image build and Compose networking.
- Real IE11 runtime.
- A manual assistive-technology review beyond the automated axe scans.
- Independent security review or penetration test.
- Privacy, legal, or tax review.
- A live production TLS deployment and reverse proxy behavior on the operator
  host. The `v0.2.0` release artifact and [Server deployment](docs/DEPLOYMENT.md)
  runbook are available.
- A production restore on the operator host. The scratch restore drill passed.
- High availability or failover.
- Digitally signed release artifacts. The release publishes SHA-256 checksums,
  not signatures.

Do not convert any of these into a pass claim without a dated record naming the
command, environment, commit, and reviewer.

## 11. Source and feature audit (2026-12-11)

A fresh HTTPS clone of
<https://github.com/biszdevelopers/dev-coins> at commit `65f0284` was checked for
the public source path. The repository has no submodules and no Git LFS
requirement; CMake fetches Drogon and GoogleTest at their pinned versions.

The feature audit used a disposable PostgreSQL 18 database (`dcms_verify_20261211`)
with migrations 001 through 042 and development seed data. The running server was
the current `build/dev` binary. Results:

| Check | Result |
|---|---|
| CTest | 357/357 passed |
| API smoke and security | 23/23 passed |
| Extended integration | 12/12 passed on a fresh seed |
| Archive and card market | 8/8 passed |
| Build Lab engine and API | 10/10 passed |
| Build Lab authoring | 8/8 passed |
| AI subsidy | 10/10 passed |
| Member lifecycle | 8/8 passed |
| Atlas campaign and challenges | 10/10 passed on a fresh seed |
| Atlas authoring | 7/7 passed |
| Evidence uploads and review | 11/11 passed |
| Governance timers | 5/5 passed |
| Treasury procurement and shop | 11/11 passed |
| Printing and fulfillment | 7/7 passed |
| Sanctions | 5/5 passed |
| Community objectives | 4/4 passed |
| Profiles and mastery | 6/6 passed |
| Abuse review | 4/4 passed |
| Content proposals | 4/4 passed |
| Evidence retention and scanner | 4/4 passed |
| Service marketplace | 4/4 passed |
| Asset lifecycle | 5/5 passed |
| Sanction penalties | 3/3 passed |
| Deadline suspensions | 2/2 passed |
| Defence | 4/4 passed |
| Verification records | 2/2 passed |
| Database integrity | 7/7 passed |
| Authenticated load | 200 requests, concurrency 8, 0 errors, 1626 req/s, p95 7.59 ms |
| Frontend build and ES5 scan | Passed |
| Browser member flows (2026-12-11) | 5/5 passed |
| Accessibility axe scans (2026-12-11) | 3/3 passed, including dark mode |
| VitePress documentation build | Passed |

The audit found no unimplemented software feature from `PLAN.md`. Several
intermediate failures were test-harness conditions, not product defects:
running the destructive extended suite after smoke without reseeding, running
Atlas after chapters were already completed, and invoking suites that start the
CLI while the test process still pointed at the default `.env` database. Rerunning
under the documented fresh-seed and matching-environment conditions passed. The
black-box suites are destructive and are not idempotent; use a fresh seed or a
disposable database.

The remaining gaps are external or manual gates: independent security, privacy,
legal, and tax review; a live TLS deployment; a manual assistive-technology
review; a vendor-specific print/carrier API; external index calibration; IE11
runtime; signed release artifacts; and high availability. These are documented
in [KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md) and
[NEXT_STEPS.md](docs/development/NEXT_STEPS.md).





