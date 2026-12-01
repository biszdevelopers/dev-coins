# Development

This document describes the intended development workflow for DCMS. Commands
are not claims that the current tree builds, starts, or passes tests. The
repository is under active implementation. Record actual results in
`docs/development/IMPLEMENTATION_STATUS.md` if that file exists, or in
[KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md) until it does.

Related documents:

- [Architecture](../architecture/ARCHITECTURE.md)
- [Decisions](DECISIONS.md)
- [Known limitations](KNOWN_LIMITATIONS.md)
- [Contributing](../../CONTRIBUTING.md)

## 1. Toolchain

| Tool | Version or requirement | Source |
|---|---|---|
| CMake | 3.24 or newer | `CMakeLists.txt` |
| C++ | C++17, extensions off | `CMakeLists.txt` |
| Compiler | MSVC 2022, or GCC/Clang with C++17; the helper uses MSYS2 UCRT64 GCC | Presets, `dcms.ps1`, CI |
| Ninja | Any recent version | `CMakePresets.json` |
| Drogon | v1.9.9 when fetched by CMake | `CMakeLists.txt` |
| PostgreSQL | 18 used by the helper and CI; schema minimum 13 because it calls `gen_random_uuid()` | `dcms.ps1`, CI, schema |
| libsodium | Development headers and library | `CMakeLists.txt` |
| OpenSSL | Development headers and library | `CMakeLists.txt` |
| jsoncpp, zlib, brotli, c-ares, libuuid | Drogon dependencies | CI and MSYS2 package list |
| GoogleTest | v1.14.0 when fetched by CMake | `CMakeLists.txt` |
| PowerShell | 5.1 or newer; 7 recommended | `dcms.ps1` |
| Node.js | 24 recommended; 20 minimum in the helper check | `dcms.ps1`, CI |
| pnpm | 12.14.0 | `package.json`, CI |
| TypeScript | 5.9.3 | `package.json` |
| Rollup | 4.69.1, IIFE bundle for ES5 output | `package.json`, `rollup.config.mjs` |
| oxlint, oxfmt | 1.96.0 / 0.81.0 | `package.json` |

No version has been certified as a supported production combination. The
CMake presets are Windows-oriented and assume dependencies under
`C:/msys64/ucrt64`.

## 2. First-time setup (intended)

With MSYS2 UCRT64, the intended development packages are:

- `mingw-w64-ucrt-x86_64-cmake`
- `mingw-w64-ucrt-x86_64-ninja`
- `mingw-w64-ucrt-x86_64-gcc`
- `mingw-w64-ucrt-x86_64-libsodium`
- `mingw-w64-ucrt-x86_64-openssl`
- `mingw-w64-ucrt-x86_64-postgresql`
- `mingw-w64-ucrt-x86_64-jsoncpp`
- `mingw-w64-ucrt-x86_64-zlib`
- `mingw-w64-ucrt-x86_64-brotli`
- `mingw-w64-ucrt-x86_64-c-ares`
- `mingw-w64-ucrt-x86_64-libuuid`

Install them with the MSYS2 package manager, or provide equivalent libraries
through another toolchain. Adjust `CMAKE_PREFIX_PATH` if they are not under
`C:/msys64/ucrt64`.

The helper is present:

```powershell
.\dcms.ps1 setup
.\dcms.ps1 doctor
```

`setup` creates `.env` with generated local credentials, initializes a
project-local PostgreSQL cluster under `.local/pgdata`, applies migrations,
configures CMake, and installs frontend dependencies when pnpm is available.
`doctor` checks the compiler, CMake, Ninja, Drogon, PostgreSQL, Node, pnpm,
TypeScript, Rollup, database connectivity, `.env`, and the MFA key. Its output
is a readiness report, not a test result.

## 3. Build

```powershell
cmake --preset dev
cmake --build --preset dev
```

Release:

```powershell
cmake --preset release
cmake --build --preset release
```

Run the development server:

```powershell
.\.build\dev\dcms-server.exe
```

The server loads `.env` in non-production environments, requires
`DCMS_DATABASE_URL` and a 64-hex `DCMS_MFA_KEY`, connects to PostgreSQL, serves
`frontend/public` when present, and exposes `GET /api/v1/health`. It listens on
`127.0.0.1:8080` by default. Most application routes are not implemented yet.
Do not treat a successful start as evidence that the workflows work.

If Drogon is installed locally, CMake uses it. Otherwise, with
`DCMS_FETCH_DROGON=ON`, it fetches Drogon v1.9.9 and its `trantor` submodule.
This requires network access and Git. A failed fetch is a dependency or network
problem, not evidence that the code is complete.

## 4. Helper commands

| Command | Intended behavior |
|---|---|
| `.\dcms.ps1 setup` | Create `.env`, initialize/start local PostgreSQL, migrate, configure CMake, install frontend dependencies |
| `.\dcms.ps1 doctor` | Report toolchain, database, config, and frontend readiness with fixes |
| `.\dcms.ps1 configure` | Configure the `dev` preset; add `-Release` for release |
| `.\dcms.ps1 build` | Build the `dev` preset; add `-Release` for release |
| `.\dcms.ps1 test` | Run CTest for the configured preset |
| `.\dcms.ps1 test:security` | Run tests plus the secret scan; sanitizers run in CI |
| `.\dcms.ps1 test:browser` | Run the frontend browser test script, once one exists |
| `.\dcms.ps1 format` | Format C++ and frontend sources |
| `.\dcms.ps1 lint` | Check C++ formatting, frontend lint, and shell syntax |
| `.\dcms.ps1 dev` | Start local PostgreSQL, the server, and the frontend dev server |
| `.\dcms.ps1 package` | Build release artifacts and stage them under `.local/package` |
| `.\dcms.ps1 db:init` | Create/start `.local/pgdata` and ensure the database |
| `.\dcms.ps1 db:migrate` | Apply `database/migrations/*.sql` in lexical order |
| `.\dcms.ps1 db:seed` | Run `dcms-server --seed-dev` with the built binary |
| `.\dcms.ps1 db:reset` | Drop and recreate the local database; requires `-Force` |

The helper changes project-local state only. It does not install machine-wide
tools. It requires PowerShell 5.1 or newer.

## 5. Tests

CMake globs `tests/unit/*.cpp` and `tests/integration/*.cpp` and links them
against GoogleTest. Those directories are not present in the current tree, so
the test target is not usable yet. A configure with `DCMS_BUILD_TESTS=ON` may
fail because `dcms-tests` has no sources. For a server-only build, configure
with `-DDCMS_BUILD_TESTS=OFF`; that is a workaround, not a test result.

When tests exist, the intended commands are:

```powershell
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

Test expectations:

- Unit tests for money parsing, formatting, ledger posting, thresholds,
  weighted median, Fisher index, and matching edge cases.
- Integration tests against a disposable PostgreSQL database for constraints,
  triggers, concurrency, idempotency, and organization isolation.
- Authorization tests for every role and cross-organization boundary.
- Golden tests for audit chain construction and tamper detection.
- Property tests for supply invariants and balance non-negativity.

Do not record a test as passing unless it was run on the stated commit and
environment. Do not commit generated test reports without the command used.

## 6. Local database

Preferred path:

```powershell
.\dcms.ps1 db:init
.\dcms.ps1 db:migrate
```

`db:init` creates a project-local PostgreSQL cluster under `.local/pgdata` on
port 55432 and writes credentials to `.env`. `db:migrate` applies each SQL file
in lexical order and records it in `schema_migrations`.

The server also has a migration runner:

```powershell
$env:DCMS_DATABASE_URL = "postgresql://dcms:change-me@127.0.0.1:55432/dcms"
.\.build\dev\dcms-server.exe --migrate
```

Manual `psql` is a fallback:

```powershell
psql -U postgres -c "CREATE ROLE dcms LOGIN PASSWORD 'change-me';"
psql -U postgres -c "CREATE DATABASE dcms OWNER dcms;"
psql "postgresql://dcms:change-me@localhost:5432/dcms" -v ON_ERROR_STOP=1 -f database/migrations/001_initial_schema.sql
psql "postgresql://dcms:change-me@localhost:5432/dcms" -v ON_ERROR_STOP=1 -f database/migrations/002_roles.sql
```

The runner applies each file in its own transaction. A migration that does not
record itself in `schema_migrations` may run again on the next invocation; the
helper warns about this.

Local database rules:

- Use a disposable database for tests.
- Do not point tests at a database containing real data.
- Do not edit a migration that has been applied to a shared environment.
- Keep credentials out of shell history and source control.
- Use `ON_ERROR_STOP=1` so a failed statement does not leave a partial schema.
- Do not run `db:reset -Force` against anything but a local disposable cluster.

## 7. Migrations policy

1. Migrations are forward-only. The runner applies up migrations and does not
   roll back a committed file. Do not add down migrations.
2. Use a new, ordered file for every change. The current naming pattern is
   `NNN_description.sql`.
3. Never edit an applied migration. Add a corrective migration.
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

## 8. Formatting and linting

Intended and configured checks:

- C++ compiler warnings: `/W4 /permissive-` on MSVC, or
  `-Wall -Wextra -Wpedantic` on GCC/Clang. Warnings should be fixed, not
  disabled without a comment.
- `clang-format` through `.\dcms.ps1 format` and `.\dcms.ps1 lint`. If no
  `.clang-format` exists, the helper uses the LLVM style. Add a project
  configuration before enforcing a different style.
- `clang-tidy` in the security workflow. The check set is the tool default; it
  is not yet a project-specific policy.
- Sanitizers: the security workflow builds with AddressSanitizer and
  UndefinedBehaviorSanitizer. ThreadSanitizer is a design requirement but is
  not in the current workflow.
- Frontend: `oxlint` and `oxfmt` through pnpm scripts. The TypeScript target is
  ES5 and the bundle is Rollup IIFE. A browser test script is not present yet.
- Shell: `bash -n` syntax check through `.\dcms.ps1 lint` when bash is
  available.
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

### Documentation

- ASCII punctuation only.
- State whether a component is present, partial, or planned.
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
to money, ledger, governance thresholds, audit, authentication, or authorization
requires a second reviewer with relevant experience.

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
- [ ] Tests are added or updated, and the result is recorded.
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
| Test target has no sources | Add tests under `tests/unit` or `tests/integration`; the directories are currently absent |
| Server starts but most routes 404 | Expected: only `GET /api/v1/health` is registered |
| Server exits with `DCMS_MFA_KEY must be 64 hexadecimal characters` | Run `.\dcms.ps1 setup` or provide a 64-hex key in `.env` |
| Server exits with `DCMS_DATABASE_URL is not set` | Run `.\dcms.ps1 setup` or set the variable in `.env` |
| Migration fails midway | Use `ON_ERROR_STOP=1`; inspect the transaction state; restore from a disposable database |
| IE11 script error | Check for unsupported syntax or APIs; the build target is ES5, not a guarantee that every API exists |

## 13. Current status

Present, unverified:

- CMake build definition and presets.
- Server entry point with configuration, database initialization, static
  frontend serving, health route, migration command, and development seed.
- Money, ledger rules and posting, voting, valuation, matching, and index math.
- Audit writer and verifier.
- Session lookup, Argon2id/TOTP helpers, CSRF guard, and security headers.
- Schema migrations 001 through 004 and role seed.
- TypeScript frontend source and ES5 build output.
- Operations scripts, Docker files, backup/restore helpers, and CI workflows.
- `dcms.ps1` helper.

Partial or absent:

- HTTP routes beyond `GET /api/v1/health`.
- Login, logout, and account management routes.
- Governance proposal, vote, and execution workflow.
- Bounty, asset, auction, market, index, and disclosure workflows.
- Tests and recorded test results.
- Audit head anchoring in the verifier.
- Independent security, privacy, legal, and tax review.

See [KNOWN_LIMITATIONS.md](KNOWN_LIMITATIONS.md) and
[NEXT_STEPS.md](NEXT_STEPS.md).
