# Development

This document describes the DCMS development workflow. The commands below were
exercised on Windows 11; the current recorded results are dated 2026-12-18 and
are in [TEST_RESULTS.md](../../TEST_RESULTS.md). Items without a dated result are
marked as not tested or deferred.

Related documents:

- [Architecture](../architecture/ARCHITECTURE.md)
- [Decisions](DECISIONS.md)
- [Known limitations](KNOWN_LIMITATIONS.md)
- [Implementation status](../../IMPLEMENTATION_STATUS.md)
- [Build and release](../../BUILDING.md)
- [Source checkout](SOURCE_CHECKOUT.md)
- [Server deployment](../DEPLOYMENT.md)
- [Contributing](../../CONTRIBUTING.md)

## 1. Toolchain

| Tool | Version or requirement | Source |
|---|---|---|
| CMake | 3.24 or newer | `CMakeLists.txt` |
| C++ | C++17, extensions off | `CMakeLists.txt` |
| Compiler | GCC 16.2.0 (MSYS2 UCRT64) used for the recorded build; MSVC 2022 or Clang with C++17 supported by CMake | Presets, Makefile, CI |
| Ninja | Used by both presets | `CMakePresets.json` |
| Drogon | v1.9.9 when fetched by CMake | `CMakeLists.txt` |
| PostgreSQL | 18 used for the recorded tests; schema minimum 13 because it calls `gen_random_uuid()` | Compose, CI, schema |
| SQLite | 3.x embedded via the system `libsqlite3` library | `CMakeLists.txt`, CI, schema |
| libsodium | Development headers and library | `CMakeLists.txt` |
| OpenSSL | Development headers and library | `CMakeLists.txt` |
| jsoncpp, zlib, brotli, c-ares, libuuid | Drogon dependencies | CI and MSYS2 package list |
| GoogleTest | v1.14.0 when fetched by CMake | `CMakeLists.txt` |
| Node.js | 24 used for the recorded build; 20 minimum | `package.json`, CI |
| pnpm | 12.14.0 | `package.json`, CI |
| TypeScript | 5.9.3 | `package.json` |
| Rollup | 4.69.0, IIFE bundle for ES5 output | `package.json`, `rollup.config.mjs` |
| oxlint, oxfmt | 1.95.0 / 0.80.0 | `package.json` |
| Playwright | 1.56.1, headless Chromium | `package.json`, `playwright.config.mjs` |

No version has been certified as a supported production combination. The CMake
presets are portable. On Windows the Makefile and CMake use `C:/msys64/ucrt64`
when it exists; otherwise pass `-DCMAKE_PREFIX_PATH=/path/to/prefix`. CI
exercises Linux and Windows.

## 2. First-time setup

Clone the public repository first:

```bash
git clone https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
```

Use the SSH URL if your GitHub account has a key. Tag checkout, source archives,
update commands, and clone troubleshooting are in
[Source checkout](SOURCE_CHECKOUT.md).

With MSYS2 UCRT64, the tested development packages are:

- `mingw-w64-ucrt-x86_64-cmake`
- `mingw-w64-ucrt-x86_64-ninja`
- `mingw-w64-ucrt-x86_64-gcc`
- `mingw-w64-ucrt-x86_64-make`
- `mingw-w64-ucrt-x86_64-libsodium`
- `mingw-w64-ucrt-x86_64-openssl`
- `mingw-w64-ucrt-x86_64-postgresql`
- `mingw-w64-ucrt-x86_64-sqlite3`
- `mingw-w64-ucrt-x86_64-jsoncpp`
- `mingw-w64-ucrt-x86_64-zlib`
- `mingw-w64-ucrt-x86_64-brotli`
- `mingw-w64-ucrt-x86_64-c-ares`
- `mingw-w64-ucrt-x86_64-libuuid`

Install them with the MSYS2 package manager, or provide equivalent libraries
through another toolchain. Adjust `CMAKE_PREFIX_PATH` if they are not under
`C:/msys64/ucrt64`.

The task runner is the primary interface:

```bash
make setup
make doctor
```

`make setup` creates `.env` with generated secrets and installs frontend
dependencies. It never overwrites an existing `.env`. `make doctor` reports the
compiler, CMake, Ninja, PostgreSQL, Node, pnpm, Docker, and configuration
status. Its output is a readiness report, not a test result.

There is no hidden database setup. `make db-init` creates an isolated
PostgreSQL cluster under `.local/pgdata` on `DCMS_DB_PORT` (default 55432),
creates the role and database from `.env`, and starts it. Use `make db-stop`
and `make db-start` to manage it. To use a system PostgreSQL service instead,
skip `db-init`, set `DCMS_DATABASE_URL`, and run `make migrate`. Compose
publishes PostgreSQL on 55433 (`DCMS_DB_HOST_PORT`).

## 3. Build

```bash
make              # C++ binaries plus ES5 frontend assets
make compile      # C++ only
make assets       # frontend only
make test         # build and CTest
```

Release, install, and package for local inspection:

```bash
make release
sudo cmake --install build/release --prefix /usr/local
make package      # dist/ plus a versioned tarball
```

Production does not build from source on the server. The supported production
artifact is produced by `.github/workflows/release.yml` and published on GitHub
Releases as a Linux `tar.gz` and a Windows `zip` after a `v*` tag passes the
Release build and tests. See [BUILDING.md](../../BUILDING.md) for the pipeline
and [Server deployment](../DEPLOYMENT.md) for the server runbook (Linux systemd
and Windows service, PostgreSQL roles and SQLite, migrations, TLS, upgrades,
rollback, and backups).

Equivalent raw CMake:

```bash
cmake --preset dev
cmake --build --preset dev --parallel
ctest --preset dev --output-on-failure
```

The Release build passed locally and in the GitHub Actions Linux and Windows
Release jobs on 2026-12-19. The `dev` preset compiled the server, simulator, and
test executables on the same toolchain; the published `v0.4.2` artifacts are the
production handoff.

Run the development server:

```bash
make run
```

The server loads `.env` in non-production environments, requires
`DCMS_DATABASE_URL` (PostgreSQL) or `DCMS_DATABASE_PATH` (SQLite) and a 64-hex
`DCMS_MFA_KEY`, connects to the selected database, serves
`frontend/public` (or `DCMS_STATIC_DIR`), and registers the full controller set
plus `GET /api/v1/health`. It listens on `127.0.0.1:8080` by default. A
successful start is not itself evidence that a workflow works; use the suites in
section 5 and the recorded results.

If Drogon is installed locally, CMake uses it. Otherwise, with
`DCMS_FETCH_DROGON=ON`, it fetches Drogon v1.9.9 and its `trantor` submodule.
This requires network access and Git. A failed fetch is a dependency or network
problem, not evidence that the code is complete.

Other server commands:

```bash
./build/dev/dcms-server --migrate
./build/dev/dcms-server --seed-dev
./build/dev/dcms-server --list-members
./build/dev/dcms-server --add-admin admin "Club Administrator"
./build/dev/dcms-server --create-classroom classroom-one "Classroom One"
```

Member and role commands read `DCMS_ADMIN_PASSWORD`. The interactive alternative
is `pnpm run db:tui` (or `make db-tui`). See
[First Run](../FIRST_RUN.md) for the production bootstrap and the full command
set.

The classroom command creates a `GAME_SIMULATION` organization, a teacher
account with administrative and DMC roles, a demo student, simulated genesis
balances, fictional inventory, and a simulation disclosure. The generated
passwords are printed once. See [CLASSROOM_MODE.md](../classroom/CLASSROOM_MODE.md).

## 4. Task commands

| Command | Behavior |
|---|---|
| `make setup` | Create `.env` with generated secrets and install frontend dependencies |
| `make doctor` | Report toolchain, database, config, and frontend readiness |
| `make` / `make build` | Build C++ and frontend assets |
| `make compile` | Configure and build C++ only |
| `make assets` | Typecheck and bundle the ES5 frontend |
| `make test` | Run CTest |
| `make release` | Build the optimized release preset |
| `make run` | Build and start the server |
| `make bootstrap` | Setup, create the local PostgreSQL cluster, migrate, seed, build |
| `make db-tui` | Interactive member, administrator, role and password TUI |
| `make db-up` / `db-down` / `db-logs` | Manage the Compose PostgreSQL service |
| `make migrate` | Apply the selected engine's migrations with the built server |
| `make seed` | Load development seed data |
| `make e2e` | Run Playwright browser tests |
| `make smoke` / `extended` | Run the black-box API suites |
| `make screenshots` | Capture documentation screenshots |
| `make format` | Format C++ and frontend sources |
| `make lint` | Lint frontend sources |
| `make docs` / `docs-dev` | Build or preview VitePress |
| `make package` | Release install under `dist/` plus a tarball |
| `make security` | Run the secret scan |
| `make clean` / `distclean` | Remove build output, or build output and dependencies |

The Makefile changes project-local state only. It does not install machine-wide
tools. Run it from the MSYS2 UCRT64 shell on Windows.

## 5. Tests

### 5.1 Build and unit tests

```powershell
cmake --preset dev
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

CTest registers GoogleTest cases from two executables plus the money fuzz
driver:

- `dcms-tests`: 181 cases covering money, ledger, matching, voting, weighted
  median and Fisher, valuation, canonical JSON, password hashing, TOTP, and
  encryption helpers.
- `dcms-domain-tests`: 175 domain cases, a subset of the same domain tests
  compiled without the server layer.
- `dcms-fuzz-money`: one deterministic fuzz-driver registration.

CTest therefore reports 357 registrations, which are not 357 unique test
definitions. The recorded run passed. You can also run either executable
directly:

```powershell
.build\dev\dcms-tests.exe
.build\dev\dcms-domain-tests.exe
```

### 5.2 API smoke suite

With the server running against a freshly seeded development database:

```powershell
python scripts/smoke-test.py
```

The suite passed 23 of 23 on 2026-12-10. It covers health, login, CSRF, SQL
injection on login, wallet IDOR, transfer and idempotency, a DMC proposal with
atomic issuance, bounty lifecycle and envelope, market matching, asset
acquisition and issuance, auction bids and escrow, stale index behavior,
reports and authorization, audit verification, privacy export and deletion
request, admin member creation, disclosures, privilege escalation, stored XSS
treated as plain text, oversized requests, login throttling, and logout.

### 5.3 Extended integration suite

The smoke and extended suites mutate the development database. Reset and
reseed before repeating them.

```powershell
python scripts/extended-test.py
```

The suite passed 12 of 12 on 2026-12-10. It covers password change, session-bound
MFA lifecycle, suspension and pseudonymization, bounty revision and reward,
retirement with unanimous rejection, exchange cancel and self-trade prevention,
a concurrent double-spend race, auction settlement, auction dispute and refund,
asset valuation, and the verified index path with sufficient observations.

### 5.4 Browser and frontend checks

```powershell
pnpm build
pnpm test:browser
```

`pnpm build` runs TypeScript type checking, compiles to ES5, bundles with
Rollup as an IIFE, copies CSS into `frontend/public/css`, and scans the bundle
for ES5 parse errors and forbidden runtime APIs. On 2026-12-19 the Playwright
suite passed 13 of 13 in headless Chromium: five accessibility tests covering
50 light/dark page scans of the login page, every member page, every tab, and
the admin control plane, plus eight member/reviewer flows covering desktop,
375px, 320px, dark-mode surface checks, CSP, cache headers, session expiry,
logout, and login forms. The member flow signs in, traverses every member page
and tab, checks narrow viewports, verifies logout, and opens the evaluator
review workspace.

`pnpm check:es5` can be run separately after a build.

### 5.5 Simulator

```powershell
.build\dev\dcms-sim.exe --self-test
```

All 10 scenarios passed on 2026-12-01. Re-running with the same seed produced
identical reports.

### 5.6 Ledger reconciliation

After the live API flows, the supply report returned zero unbalanced ledger
transactions and zero wallet-cache mismatches. The smoke suite asserts the
reconciliation fields. See [TEST_RESULTS.md](../../TEST_RESULTS.md).

### 5.7 What is not covered

Do not record a test as passing unless it was run on the stated commit and
environment. The following are not covered by the recorded suites:

- IE11 runtime. The bundle is ES5-parse checked; IE11 is retired and was not
  available.
- A live production TLS deployment on the operator's server.
- An exhaustive authorization matrix for every role and resource.
- Independent security, privacy, legal, or tax review.

Sanitizers, ThreadSanitizer, dependency scans, load testing, and the restore
drill have recorded results in [TEST_RESULTS.md](../../TEST_RESULTS.md). The
GitHub Actions release workflow repeats the Release build, CTest, the native
PostgreSQL migration/integration test, and the smoke suite before packaging.

## 6. Local database

Preferred path:

```bash
make db-init    # create/start the local cluster and database
make migrate
```

`make db-init` creates a PostgreSQL cluster under `.local/pgdata` on
`DCMS_DB_PORT` (default 55432), starts it, and creates the role and database
from `.env`.
`make migrate` runs the server migration runner, which applies each SQL file in
its own transaction and records it in `schema_migrations`.

With an existing PostgreSQL, create the role and database, point
`DCMS_DATABASE_URL` at it, then run `make migrate`:

```bash
psql -U postgres -c "CREATE ROLE dcms LOGIN PASSWORD 'change-me';"
psql -U postgres -c "CREATE DATABASE dcms OWNER dcms;"
```

Manual `psql` against the migration files is a fallback only; the server runner
is the source of truth. Continue through the latest file in
`database/migrations-postgres` (or `database/migrations-sqlite` for SQLite) in
lexical order. A migration that does not record itself in `schema_migrations`
may run again on the next invocation.

Local database rules:

- Use a disposable database for tests.
- Do not point tests at a database containing real data.
- Do not edit a migration that has been applied to a shared environment.
- Keep credentials out of shell history and source control.
- Use `ON_ERROR_STOP=1` so a failed statement does not leave a partial schema.
- Never run `docker compose down -v` against a database whose data you need.

## 7. Migrations policy

1. Migrations are forward-only. The runner applies up migrations and does not
   roll back a committed file. Do not add down migrations.
2. Use a new, ordered file for every change. The current naming pattern is
   `NNN_description.sql`.
3. Never edit an applied migration. Add a corrective migration. Migration 006
   is an example: it normalizes existing threshold rows instead of editing 001.
4. Wrap related statements in a transaction when PostgreSQL allows it. Some
   operations, such as certain `ALTER TYPE` changes, require separate steps.
5. Test on a copy of a realistic schema, not only an empty database.
6. Include constraints, indexes, and comments that explain non-obvious rules.
7. Preserve `organization_id` on organization-owned tables.
8. Do not add `ON DELETE CASCADE` to financial or audit records. Deleting a
   member must not delete ledger history.
9. For a destructive change, require a backup, a rollback plan, and a review.
10. A migration that changes money, thresholds, or audit behavior requires a
    second reviewer.

The runner does not support checksums, down migrations, or a dry run. See
[KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md).

## 8. Formatting and linting

Configured checks:

- C++ compiler warnings: `/W4 /permissive-` on MSVC, or
  `-Wall -Wextra -Wpedantic` on GCC/Clang. Warnings should be fixed, not
  disabled without a comment.
- `clang-format` through `make format`. If no `.clang-format` exists, the tool
  uses the LLVM style. Add a project configuration before enforcing a different
  style.
- `clang-tidy` in the security workflow.
- Sanitizers: the security workflow builds with AddressSanitizer and
  UndefinedBehaviorSanitizer on Linux with GCC and Clang. ThreadSanitizer runs
  in the security workflow and was also run under WSL; the 181 unit and 175
  domain results are recorded.
- Frontend: `oxlint` and `oxfmt` through pnpm scripts. The TypeScript target is
  ES5 and the bundle is Rollup IIFE. `make e2e` runs Playwright.
- ES5 guard: `pnpm check:es5` parses the bundle and rejects forbidden runtime
  APIs.
- Shell: `bash -n` for operational shell files.
- Documentation: ASCII punctuation, working relative links, and no claims of
  test results that were not produced.

Do not add a formatter run that rewrites unrelated files in the same commit as
a logic change.

## 9. Coding conventions

### C++

- C++17, no compiler extensions.
- Follow the surrounding style. The tree uses four spaces, braces on their own
  lines, and `namespace dcms`.
- Use RAII. Avoid raw owning pointers.
- Never use floating point for money. Use `MinorUnits` and integer arithmetic.
- Validate at boundaries; trust internal invariants.
- Use parameterized SQL. Never concatenate user input into SQL.
- Do not catch and ignore exceptions. Fail closed.
- Do not put `using namespace` in headers.
- Include what you use.
- Comments explain why, not what. Keep them short.
- Do not log secrets or full personal data.

### Database

- Snake case for tables and columns.
- `timestamptz` for timestamps.
- `organization_id` on organization-owned tables.
- Constraints for invariants that must never be violated.
- Append-only tables reject updates and deletes.
- Indexes for known query paths, especially the open order book.
- No cascading deletion of financial or audit records.

### TypeScript and browser

- Compile to ES5. Do not use APIs that require a polyfill without adding one.
- No framework. Use small modules and explicit DOM updates.
- Use `XMLHttpRequest` for the IE11 baseline unless a reviewed wrapper is
  added.
- Use `textContent` for untrusted text. Do not assign untrusted strings to
  `innerHTML`.
- No `eval`, `new Function`, or string timers.
- No third-party scripts without a CSP and privacy review.
- Keep forms accessible: labels, focus states, keyboard operation, error text.
- Do not hide authorization logic in the client.
- Refresh dynamic lists by polling. The exchange uses a 10-second interval;
  live push is deferred.

### Documentation

- ASCII punctuation only.
- State whether a component is implemented, tested, partially tested, not
  tested, or deferred.
- Distinguish policy from implementation.
- Link related documents.
- Do not invent API endpoints, test results, certifications, or legal
  approvals.

## 10. Commit and pull request flow

1. Open or reference an issue for non-trivial work.
2. Create a branch with a short name, for example `ledger-posting` or
   `fix-session-expiry`.
3. Keep commits focused. Do not mix formatting, refactoring, and behavior in
   one commit unless inseparable.
4. Sign off every commit with the Developer Certificate of Origin:

   ```powershell
   git commit -s -m "Add ledger posting validation"
   ```

5. Run the relevant build and tests. Record what you ran.
6. Open a pull request with:
   - what changed and why;
   - security and privacy impact;
   - migration impact;
   - tests run and results;
   - screenshots for UI changes;
   - documentation changes.
7. Address review comments. Do not force-push over review history unless the
   maintainer asks.
8. Squash or merge according to the repository policy. Keep the DCO sign-off.

Security-sensitive changes require a reviewer who is not the author. A change
to money, ledger, governance thresholds, audit, authentication, or
authorization requires a second reviewer with relevant experience.

## 11. Definition of done

A change is done when:

- [ ] The behavior is implemented, not only described.
- [ ] Money uses integer minor units and has tests for edge cases.
- [ ] Authorization is server-side and tested for the relevant roles.
- [ ] Organization scope is enforced.
- [ ] Ledger changes preserve double-entry and non-negative member balances.
- [ ] Audit events are written for material actions.
- [ ] Idempotency is handled for retryable commands.
- [ ] A migration is added if the schema changes, and it is tested.
- [ ] Tests are added or updated, and the result is recorded with date,
      command, commit, and environment.
- [ ] The build is warning-clean on the supported toolchain.
- [ ] No secrets or personal data are added to source control.
- [ ] Documentation and the changelog are updated when behavior changes.
- [ ] The threat model is updated for a new trust boundary or data flow.
- [ ] A reviewer has approved the change.

For UI work, also verify keyboard access, focus behavior, and the target
browser. For documentation work, verify relative links and that planned
behavior is labeled.

## 12. Troubleshooting

| Symptom | Check |
|---|---|
| CMake cannot find Drogon | Install Drogon or allow the fetch; check network and Git |
| CMake cannot find libsodium or OpenSSL | Check `CMAKE_PREFIX_PATH` and package installation |
| PostgreSQL rejects `gen_random_uuid()` | Use PostgreSQL 13 or newer, or enable the extension |
| Test target has no sources | Confirm tests exist under `tests/unit`; CTest registers two executables from that directory |
| Server starts but a route returns 404 | Confirm the controller header is included and auto-registered, the path matches `METHOD_LIST_BEGIN`, and the binary was rebuilt |
| Server exits with `DCMS_MFA_KEY must be 64 hexadecimal characters` | Run `make setup` or provide a 64-hex key in `.env` |
| Server exits with `DCMS_DATABASE_URL is not set` | Run `make setup` or set the variable in `.env` |
| Login returns 409 `ORGANIZATION_REQUIRED` | The username exists in more than one organization; supply `organization_slug` |
| Login returns 429 `TOO_MANY_ATTEMPTS` | Five failures in five minutes from the same IP and username; wait or restart the local server to clear the in-process limiter |
| Migration fails midway | Use `ON_ERROR_STOP=1`; inspect the transaction state; restore from a disposable database |
| Smoke or extended suite fails after a first run | Both mutate the development database; reset and reseed before repeating |
| `pnpm check:es5` fails | Find the unsupported syntax or forbidden API in the bundle; do not weaken the check |
| IE11 script error | The bundle is ES5-parse verified but IE11 runtime is not tested; check unsupported APIs and polyfills |

## 13. Current status

Implemented and tested on 2026-12-19:

- CMake build, server, simulator, and test executables on the Windows UCRT64
  toolchain and Linux GCC.
- GitHub Actions Linux and Windows Release builds, CTest, native PostgreSQL 18
  and SQLite integration tests, artifact packaging, checksum generation, and the
  `v0.4.2` GitHub Release (Linux `tar.gz` and Windows `zip`).
- Dual PostgreSQL 18 and SQLite 3 backends behind one persistence-neutral
  repository layer (45 repositories, zero raw SQL in services or controllers).
- Admin control plane with overview, 22 module feature flags, maintenance mode,
  member search/role editing, settings editor, MFA step-up, reason recording,
  and audit view.
- Full HTTP controller set for auth, members, wallets, transfers, governance,
  bounties, exchange, treasury and auctions, index, reports, audit, privacy,
  disclosures, admin, and complaints.
- Ledger, matching, voting, valuation, and index domain logic with 181 unit and
  security cases and 175 domain cases.
- Audit writer, signed snapshots, and the anchored verifier.
- Argon2id and TOTP helpers, sessions, CSRF guard, security headers, and login
  throttling.
- Generated PostgreSQL and SQLite migrations with equivalent schema, covered by
  the database integrity suite and both-engine HTTP suites.
- TypeScript frontend, ES5 bundle, admin dashboard, and Playwright browser tests.
- Smoke, extended, subsystem, transfer, restore-drill, and benchmark tools.
- Makefile and CMake preset build and test paths.

Implemented, not covered by the recorded suites:

- Classroom CLI and the seeded classroom workflow.

Not tested, deferred, or accepted residual:

- IE11 runtime.
- A live production TLS deployment on a specific operator server; the Linux and
  Windows release artifacts and the [Server deployment](../DEPLOYMENT.md) runbook
  are available.
- Independent security, privacy, legal, and tax review.
- Manual assistive-technology review.
- Database row-level security is an accepted residual; organization scope is
  application-enforced.

See [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md),
[NEXT_STEPS.md](NEXT_STEPS.md), and
[IMPLEMENTATION_STATUS.md](../../IMPLEMENTATION_STATUS.md).

