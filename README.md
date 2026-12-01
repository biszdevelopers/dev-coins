# DCMS - DevCoin Monetary System

DCMS is self-hostable, Apache-2.0 software for running a small internal
educational economy. It provides a double-entry ledger, governed issuance and
retirement, bounties, club asset records, a limit-order marketplace, a
purchasing-power index, and tamper-evident audit records. The first intended
deployment is a Developers' Club.

> **Implementation status: in progress and unverified.** The repository now
> contains a C++17 server, domain and application modules, an initial
> PostgreSQL schema, a TypeScript frontend, operations scripts, and CI
> definitions. There are no recorded build or test results, the HTTP API
> currently exposes only a health route, and many workflows are not wired end
> to end. Treat behavior as unverified. See [Status honesty](#status-honesty).

## What it is

- An internal accounting and governance system for a defined organization.
- A double-entry ledger in which every DC amount is an integer number of minor
  units. 1 DC = 100 minor units.
- A governance workflow in which only the DevCoin Monetary Council (DMC) can
  authorize issuance or retirement, with recorded rationale and votes.
- A marketplace for club-recognized goods priced in DC. Trades are matched by
  price and time, with partial fills and escrow for physical goods.
- A record-keeping system for club-owned assets, valuations, bounties, and
  educational rewards.
- An audit tool: append-only ledger entries, append-only audit events, and a
  per-organization hash chain that makes silent edits detectable.
- A classroom simulation option (`GAME_SIMULATION`) that is visibly separate
  from live records.

## What it is not

- **Not legal tender, a security, a deposit, e-money, or a claim on any
  reserve.** DevCoin is internally issued and has no par value, no redemption
  right, and no guaranteed value.
- **Not convertible to cash through the system.** There are no cash deposits or
  redemptions, no interest, and no dividends.
- **Not an investment or savings product.** No appreciation, return, or
  backing is promised.
- **Not a bank, payment processor, custodian, or money transmitter.**
- **Not a blockchain or cryptocurrency.** There is no distributed consensus,
  token sale, or external ledger.
- **Not a compliance certification.** Apache-2.0 licensing, a security target,
  or this documentation does not establish legal or regulatory compliance.
  Deployers must obtain their own legal, privacy, tax, and security review.
- **Not finished software.** Do not use it with real student data, real money,
  or real club assets until the gates in
  [SECURITY.md](SECURITY.md) and
  [docs/compliance/LEGAL_SAFEGUARDS.md](docs/compliance/LEGAL_SAFEGUARDS.md)
  have been met.

## Feature overview

Status values: **Present** means source exists at the time of writing.
**Partial** means some layers exist but the workflow is not complete.
**Unverified** means the source exists but this documentation does not claim it
builds, runs, or passes tests.

| Area | Intended behavior | Status |
|---|---|---|
| Money | Integer minor units, strict parse and format, no floating-point money | Present, unverified |
| Ledger | Double-entry, append-only entries, balanced transactions, non-negative member balances, control accounts | Partial: schema, triggers, domain and posting service present; no HTTP routes |
| Governance | DMC proposals, votes, quorum, recusal, thresholds, execution records | Partial: schema and voting domain present; proposal workflow and execution absent |
| Issuance and retirement | DMC-only, proposal-backed, envelope limits, no silent mint or burn | Partial: schema and ledger primitives present; proposal execution absent |
| Bounties | Rubrics, submissions, reviews, revision cycle, reward grants | Partial: schema present; workflow absent |
| Assets | Acquisition, comparables-based valuation, haircut, inventory movements | Partial: schema and valuation helper present; workflow absent |
| Marketplace | Continuous double auction, limit orders, price-time priority, partial fills, self-trade prevention, escrow | Partial: schema and matching domain present; persistence and routes absent |
| Index | DCPI weighted median, chained Fisher DC-CPI, analytics, stale indicators | Partial: schema and index math present; observation ingestion and snapshots absent |
| Audit | Append-only audit events, per-organization hash chain, auditor verification | Partial: schema, writer, and verifier present; head-anchoring gap and no routes |
| Identity | Argon2id password hashing, server sessions, CSRF tokens, roles | Partial: schema, session lookup, and crypto helpers present; login and logout routes absent |
| Web interface | TypeScript 5.9.3 to ES5, Rollup IIFE, no framework, XHR, IE11 baseline | Partial: source and build output present; behavior unverified |
| Classroom mode | Isolated `GAME_SIMULATION` organizations with simulated records | Partial: organization profile and simulated flags present; workflow absent |
| Deployment tooling | `dcms.ps1` helper, Docker files, backup scripts, CI | Present, unverified |

## Architecture summary

DCMS is a layered modular monolith. One native server process owns the HTTP API
and application logic; PostgreSQL is the system of record.

```
Browser (TypeScript -> ES5, XHR)
        |
        v
Reverse proxy (TLS)
        |
        v
Drogon HTTP server (C++17)
  controllers -> application services -> domain modules
        |
        v
PostgreSQL (ledger, governance, market, audit)
        |
        +-- libsodium (password hashing)
        +-- audit hash chain
```

- **Layers:** presentation, application, domain, infrastructure, database.
- **Database authority:** all balances, orders, trades, proposals, and audit
  events are persisted in PostgreSQL. Wallet balances are a cache maintained
  from ledger entries by trigger.
- **Transaction boundaries:** one command is one database transaction. Ledger
  balance, audit event, idempotency record, and outbox event commit together.
- **Matching:** per-market serialization in PostgreSQL, price-time priority,
  limit orders only, no DC/USD pair. The matching algorithm exists as domain
  code; persistence and HTTP wiring are not complete.
- **Isolation:** every organization-owned row carries `organization_id`.
  Live and simulation data are separated by organization and marked.

The HTTP API surface currently consists of `GET /api/v1/health`. Most
application routes are not implemented yet. A separate `docs/API.md` route
draft exists; treat it as a design proposal, not as evidence that those
endpoints are registered.

Read [docs/architecture/ARCHITECTURE.md](docs/architecture/ARCHITECTURE.md) for
the full design, including planned components.

## Quick start

These are the intended development commands. They are not a claim that the
current tree builds, starts, or passes tests. No build or test result is
recorded in this repository yet.
See [docs/development/KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md).

### Prerequisites

- Windows 10 or 11 (the presets are Windows-oriented), PowerShell 5.1 or 7
- CMake 3.24 or newer and Ninja
- A C++17 compiler (MSVC 2022, or GCC/Clang through MSYS2 UCRT64)
- PostgreSQL 18 is the version used by the helper and CI; the schema itself
  requires at least 13 because it calls `gen_random_uuid()`
- libsodium, OpenSSL, jsoncpp, zlib, brotli, c-ares, and libuuid development
  files as required by Drogon
- Git and network access for the first Drogon and GoogleTest fetch
- Node.js 24 and pnpm 12 for the frontend

### Helper workflow

The helper script is present. Its behavior is not verified by this document.

```powershell
.\dcms.ps1 setup
.\dcms.ps1 doctor
.\dcms.ps1 build
.\dcms.ps1 test
.\dcms.ps1 dev
```

`setup` creates a local `.env`, initializes a project-local PostgreSQL cluster
under `.local/pgdata`, applies migrations, configures CMake, and installs
frontend dependencies when pnpm is available. `doctor` reports toolchain and
database readiness. `dev` starts PostgreSQL, the server, and the frontend dev
server.

Because `tests/` is currently absent, CMake may fail at configure with
`DCMS_BUILD_TESTS=ON`. See
[docs/development/KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md)
for the workaround. This is not a test result.

Useful database commands:

```powershell
.\dcms.ps1 db:init
.\dcms.ps1 db:migrate
.\dcms.ps1 db:seed
```

`db:reset -Force` deletes the local database. It is destructive.

### CMake workflow

```powershell
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
.\.build\dev\dcms-server.exe
```

The server reads `.env` (except in production), requires `DCMS_DATABASE_URL`
and a 64-hex `DCMS_MFA_KEY`, connects to PostgreSQL, serves `frontend/public`
when present, and exposes `GET /api/v1/health`. The API surface beyond that
route is planned. The `dev` preset assumes dependencies under
`C:/msys64/ucrt64`; adjust `CMAKE_PREFIX_PATH` if your toolchain differs.

### Database

The preferred path is the helper:

```powershell
.\dcms.ps1 db:init
.\dcms.ps1 db:migrate
```

The server also has a migration runner:

```powershell
$env:DCMS_DATABASE_URL = "postgresql://dcms:change-me@127.0.0.1:55432/dcms"
.\.build\dev\dcms-server.exe --migrate
```

Manual `psql` is available as a fallback:

```powershell
psql -v ON_ERROR_STOP=1 -f database/migrations/001_initial_schema.sql
psql -v ON_ERROR_STOP=1 -f database/migrations/002_roles.sql
```

The runner records applied files in `schema_migrations`. See
[docs/development/DEVELOPMENT.md](docs/development/DEVELOPMENT.md) for the
migration policy.

## Repository map

| Path | Contents | Status |
|---|---|---|
| `apps/server/` | Native server entry point, configuration, health route, migration and seed commands | Present, unverified |
| `server/domain/` | Money, ledger rules, voting, valuation, matching, index math | Present, unverified |
| `server/application/` | Auth context and ledger posting service | Present, unverified |
| `server/infrastructure/` | Database, migrations, security, audit, configuration, development seed | Present, unverified |
| `server/web/` | HTTP support, auth guard, CSRF, error mapping, security headers | Present, unverified |
| `frontend/src/`, `frontend/public/` | TypeScript source, build output, HTML and CSS | Present, unverified |
| `database/migrations/` | Ordered PostgreSQL migrations and role seed | Present, draft |
| `tests/unit/`, `tests/integration/` | Test sources expected by CMake | Directory absent |
| `infrastructure/`, `scripts/` | Docker files, backup/restore, secret scan, SBOM, license inventory | Present, unverified |
| `.github/workflows/` | CI, security, sanitizer, frontend jobs | Present, results not recorded |
| `dcms.ps1` | Developer operations helper | Present, unverified |
| `docs/` | Architecture, economics, governance, privacy, security, development | Present |
| `CMakeLists.txt`, `CMakePresets.json` | Build definition and presets | Present |

## Documentation index

| Document | Purpose |
|---|---|
| [Architecture](docs/architecture/ARCHITECTURE.md) | Layers, modules, request flow, database authority, matching, audit chain, isolation, deployment |
| [Economic model](docs/economics/ECONOMIC_MODEL.md) | Issuance, retirement, valuation formula, DCPI, Fisher index, analytics, worked examples |
| [Monetary constitution](docs/economics/MONETARY_CONSTITUTION.md) | Canonical policy for the nature of DC, issuance, retirement, envelopes, DMC powers, amendment |
| [Governance](docs/governance/GOVERNANCE.md) | Roles, proposal lifecycle, thresholds, quorum, recusal, records, emergency limits |
| [Data protection](docs/privacy/DATA_PROTECTION.md) | Data inventory, purposes, retention, export, deletion, children, China |
| [Legal safeguards](docs/compliance/LEGAL_SAFEGUARDS.md) | FTC-oriented disclosures, claims register, tax, education law, independent review |
| [Threat model](docs/security/THREAT_MODEL.md) | Assets, actors, boundaries, STRIDE threats, controls, residual risks, verification |
| [Classroom mode](docs/classroom/CLASSROOM_MODE.md) | Teacher setup, isolation, assessment use, privacy |
| [Development](docs/development/DEVELOPMENT.md) | Toolchain, build, test, migrations, conventions, PR flow, definition of done |
| [Decisions](docs/development/DECISIONS.md) | Architecture decision records and consequences |
| [Known limitations](docs/development/KNOWN_LIMITATIONS.md) | Honest structural limits and unverified areas |
| [Next steps](docs/development/NEXT_STEPS.md) | Implementation-owner checklist and open work |
| [Security policy](SECURITY.md) | Reporting, supported versions, gates, out of scope |
| [Privacy notice](PRIVACY.md) | Plain-language data handling summary |
| [Contributing](CONTRIBUTING.md) | DCO, standards, tests, PR checklist, migrations |
| [Code of conduct](CODE_OF_CONDUCT.md) | Community expectations |
| [Changelog](CHANGELOG.md) | Unreleased changes |

## Status honesty

At the time of writing, the source tree contains:

- CMake build definition and presets for a C++17 build with Drogon,
  PostgreSQL, OpenSSL, libsodium, jsoncpp, and GoogleTest.
- A server entry point that loads configuration, connects to PostgreSQL,
  serves the frontend when present, exposes `GET /api/v1/health`, and supports
  `--migrate` and `--seed-dev`.
- Domain and application source for money, ledger rules and posting, voting,
  valuation, matching, index math, audit chain writing and verification,
  authentication context, sessions, and Argon2id/TOTP helpers.
- PostgreSQL migrations 001 through 004, including an initial schema, role
  seed, bounty claim fields, and an opening-reference setting.
- A TypeScript 5.9.3 frontend compiled to ES5 with Rollup, plus HTML and CSS.
- Operations scripts, Docker files, backup/restore helpers, and CI/security
  workflows.
- `dcms.ps1` with setup, doctor, build, test, format, lint, dev, package, and
  database commands.

It does not contain, as of the same snapshot:

- HTTP routes beyond the health endpoint;
- login, logout, or account-management routes;
- governance proposal, vote, and execution routes;
- marketplace, bounty, asset, auction, index, or disclosure routes;
- end-to-end tests or a `tests/` directory;
- recorded build, test, sanitizer, dependency-scan, load, or restore results;
- an independent security, privacy, legal, or tax review;
- any certification or regulatory approval.

The presence of a source file is not evidence that it compiles, is reachable,
or is correct. Documents mark components as present, partial, or planned; none
is a test result.

No claim in this repository means that a control was tested, that a review was
completed, that a certification was obtained, or that a deployment is legally
compliant. This status reflects the tree at the time the documentation was
written; concurrent implementation may have changed it. If
`docs/development/IMPLEMENTATION_STATUS.md` exists, it supersedes this summary
for build and test state; if it is absent, treat build and test state as
unverified.

## License

Apache License 2.0. See [LICENSE](LICENSE). The license covers software and
documentation in this repository. It does not grant permission to use club or
project trademarks, and it does not make DevCoin a regulated or approved
financial instrument.
