---
layout: home
title: DCMS Documentation
titleTemplate: false
description: Documentation for the DevCoin Monetary System, a self-hostable double-entry accounting and governance system for a small educational economy.

hero:
  name: DCMS
  text: DevCoin Monetary System
  tagline: Self-hostable accounting and governance software for a small educational economy. The design uses integer minor units, governed issuance, a double-entry ledger, and an append-only audit trail.
  actions:
    - theme: brand
      text: Using DCMS
      link: "@guide"
      target: _blank
      rel: noopener
    - theme: alt
      text: Administering DCMS
      link: "@app"
      target: _blank
      rel: noopener
    - theme: alt
      text: Running DCMS
      link: /FIRST_RUN

features:
  - title: Integer money, double-entry ledger
    details: Every DC amount is an integer number of minor units (1 DC = 100). Every transaction must balance, and member balances cannot go negative.
  - title: Governed issuance
    details: Only the DevCoin Monetary Council can authorize issuance or retirement, through recorded proposals, votes, rationale, thresholds and envelopes.
  - title: Audit-oriented records
    details: Ledger entries and audit events are append-only. A per-organization hash chain makes silent edits detectable, with documented gaps.
  - title: Club marketplace
    details: A limit-order market with price-time priority, partial fills and escrow for club-recognized goods. There is deliberately no DC/USD pair.
  - title: Small deployment footprint
    details: One C++17 Drogon service, one PostgreSQL 18 or SQLite 3 database, and a static TypeScript frontend. No blockchain, broker or external ledger.
  - title: Honest documentation
    details: Pages label components as implemented, tested, partially tested, not tested or deferred. Status claims are design and test statements, not certification results.
---

<DocsEntryPoints />

::: info Verified baseline, not a certification
DCMS `0.5.0` is a published pilot release with native Linux and Windows
artifacts and dual PostgreSQL 18 / SQLite 3 backends. Features and the HTTP API
may still change, and the gaps in [Known Limitations](/development/KNOWN_LIMITATIONS)
are not all closed. Do not use it with real money or real student data without
the deployment gates.

The current recorded baseline is 2026-12-28. The Release workflow builds and
tests native Linux (`dcms-linux-x86_64.tar.gz`) and Windows (`dcms-windows-x86_64.zip`)
artifacts, including 359 CTest registrations, the PostgreSQL 18 smoke suite,
SQLite smoke and feature suites, subsystem and browser checks, the bundled
member guide and staff guide with validated screenshots and headless demo
videos, sanitizer and static-analysis jobs, and checksummed package
publication. This is evidence, not a
certification. IE11 runtime and independent security, privacy, legal, and tax
reviews are not recorded. The release artifacts are available at
[GitHub Releases](https://github.com/biszdevelopers/dev-coins/releases); a live
production TLS deployment is still an operator gate. Deployers must obtain their
own reviews before using real participant data, money, or club assets. See
[Known Limitations](/development/KNOWN_LIMITATIONS).
:::

## What DCMS is, and what it is not

<div class="dcms-cols">
  <div class="dcms-panel dcms-is">
    <h3>What DCMS is</h3>
    <ul class="dcms-list">
      <li>An internal accounting and governance system for one defined organization.</li>
      <li>A double-entry ledger where every amount is an integer number of DC minor units.</li>
      <li>A workflow in which only the DevCoin Monetary Council can authorize issuance or retirement.</li>
      <li>A record-keeping system for club assets, valuations, bounties and educational rewards.</li>
      <li>A marketplace for club-recognized goods priced in DC, with limit orders and escrow.</li>
      <li>An audit tool: append-only ledger entries, append-only audit events and a per-organization hash chain.</li>
      <li>A classroom simulation option that is visibly separate from live records.</li>
    </ul>
  </div>
  <div class="dcms-panel dcms-is-not">
    <h3>What DCMS is not</h3>
    <ul class="dcms-list">
      <li>Not legal tender, a security, a deposit, e-money, or a claim on any reserve.</li>
      <li>Not convertible to cash through the system. There are no deposits, redemptions, interest or dividends.</li>
      <li>Not an investment or savings product, and no appreciation or backing is promised.</li>
      <li>Not a bank, payment processor, custodian or money transmitter.</li>
      <li>Not a blockchain or cryptocurrency. There is no distributed consensus, token sale or external ledger.</li>
      <li>Not a compliance certification. Licensing and documentation do not establish legal or regulatory compliance.</li>
      <li>Not a certified or production-reviewed deployment. The recorded baseline is a dated test record, not a security, privacy, legal, tax or release review.</li>
    </ul>
  </div>
</div>

## Architecture snapshot

```
Browser (TypeScript -> ES5, XHR, no SPA)
        |
        v
Reverse proxy (TLS)
        |
        v
Drogon HTTP server (C++17)
  controllers -> application services -> domain modules
        |
        v
PostgreSQL 18 or SQLite 3 (ledger, governance, market, audit)
        |
        +-- libsodium (Argon2id password hashing)
        +-- per-organization audit hash chain
```

- **One process, one database.** DCMS is a layered modular monolith. PostgreSQL 18 or SQLite 3 is the system of record; wallet balances are a cache maintained from ledger entries by trigger.
- **Transaction boundaries.** One command is one database transaction. Ledger balance, audit event and idempotency record commit together; the outbox table exists for future asynchronous work.
- **Organization isolation.** Every organization-owned row carries `organization_id`. Live and simulation data are separated by organization and marked.
- **HTTP API.** The server exposes `/api/v1` route families for authentication, members and wallets, ledger, governance, bounties, markets, treasury and assets, index and analytics, privacy, complaints and audit. The [HTTP API](/API) page defines the conventions and the OpenAPI 3.1 document is the normative schema.

Read [Architecture](/architecture/ARCHITECTURE) for layers, request flow, matching, audit chain and deployment topology.

## Economic safety principles

<div class="dcms-principles">
  <div>
    <h3>Integer settlement only</h3>
    <p>1 DC = 100 minor units. Settlement amounts are integers; binary floating point is never used for money or ledger arithmetic.</p>
  </div>
  <div>
    <h3>Balanced by construction</h3>
    <p>Every transaction sums to zero. A transfer or escrow hold never changes supply, and a member balance is never negative.</p>
  </div>
  <div>
    <h3>No silent mint or burn</h3>
    <p>Issuance and retirement are proposal-backed DMC actions with recorded rationale, votes, thresholds and effective dates.</p>
  </div>
  <div>
    <h3>Envelopes, not confiscation</h3>
    <p>Issuance envelopes cap categories. Retirement reduces supply but does not seize member balances.</p>
  </div>
  <div>
    <h3>No convertibility promise</h3>
    <p>There is no DC/USD market, no cash redemption and no par value. The purchasing-power index is a diagnostic, not a guarantee.</p>
  </div>
  <div>
    <h3>Tamper-evident, with gaps</h3>
    <p>Audit events form a per-organization hash chain. The verifier checks genesis, sequence continuity and the head hash; signed snapshots and external anchoring are deferred.</p>
  </div>
</div>

Read the [Economic Model](/economics/ECONOMIC_MODEL) and the [Monetary Constitution](/economics/MONETARY_CONSTITUTION) for formulas, envelopes, thresholds and worked examples.

## Screenshots

<p class="dcms-lede">Captured from the local development build using synthetic smoke-test data. These are interface references, not a production deployment.</p>

<ShotGallery />

## Documentation map

| Area | Document | What it covers |
|---|---|---|
| Overview | This page | Product boundaries, architecture summary, economic principles, screenshots |
| Architecture | [Architecture](/architecture/ARCHITECTURE) | Layers, modules, request flow, database authority, matching, audit chain, isolation |
| Economics | [Economic Model](/economics/ECONOMIC_MODEL) | Units, issuance, retirement, envelopes, valuation, DCPI, Fisher index, analytics |
| Economics | [Monetary Constitution](/economics/MONETARY_CONSTITUTION) | Canonical policy for DC, issuance, retirement, DMC powers and amendment |
| Governance | [Governance](/governance/GOVERNANCE) | Roles, capability matrix, quorum, thresholds, proposal lifecycle, recusal |
| Security | [Threat Model](/security/THREAT_MODEL) | Assets, actors, trust boundaries, STRIDE threats, controls, residual risks |
| Privacy | [Data Protection](/privacy/DATA_PROTECTION) | Data inventory, purposes, retention, export, deletion, children, transfers |
| Compliance | [Legal Safeguards](/compliance/LEGAL_SAFEGUARDS) | Required disclosures, claims register, tax records, review gates |
| Classroom | [Classroom Mode](/classroom/CLASSROOM_MODE) | Simulation isolation, teacher setup, activities, privacy, limitations |
| API | [HTTP API](/API) | Versioning, authentication, CSRF, idempotency, roles, pagination and the OpenAPI schema |
| Operations | [Server deployment](/DEPLOYMENT) | Release download from a shell, Linux and Windows setup, PostgreSQL 18 or SQLite, roles, migrations, systemd, TLS, upgrades, rollback, backups, troubleshooting |
| Operations | [Deployment readiness](/operations/DEPLOYMENT_READINESS) | Release artifact, server prerequisites, deployment sequence, operator gates |
| Development | [Source checkout](/development/SOURCE_CHECKOUT) | Clone, build, test, run, and update the source tree |
| Development | [Build and release](https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md) | GitHub Actions build, CI triggers, tags, release assets, checksums |
| Development | [Development](/development/DEVELOPMENT) | Toolchain, build, tests, migrations, conventions, pull request flow |
| Development | [Decisions](/development/DECISIONS) | Architecture decision records and their consequences |
| Development | [Known Limitations](/development/KNOWN_LIMITATIONS) | Verification status, implementation gaps, structural limits |
| Development | [Next Steps](/development/NEXT_STEPS) | Verification order, engineering sequence, release gates |

## Quick start

The documentation pages and VitePress site share the `docs/` directory as a
separate package and do not start the DCMS server.

```powershell
cd docs
pnpm install
pnpm dev
```

Production build and local preview:

```powershell
cd docs
pnpm install
pnpm build
pnpm preview
```

The commands below are the documented development workflow. The recorded
baseline used them on Windows 11. Database commands mutate local data; reseed or
use a disposable database when repeating the test suites.

Clone the source first:

```bash
git clone https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
```

The one-command development path is:

```bash
make dev          # setup, database, migrations, seed, build, and serve
```

The manual sequence is available when you want to run the steps yourself:

```bash
make setup
make doctor
make db-init
make migrate
make seed
make
make test
make run
```

The same commands work on Linux and macOS. See
[Configuration](/CONFIGURATION) for `.env`, ports, and production values,
[First Run](/FIRST_RUN) for administrator and member bootstrap, and
[Development](/development/DEVELOPMENT) for prerequisites, CMake details, and
[Known Limitations](/development/KNOWN_LIMITATIONS) before treating the baseline
as release approval.

### Production release

Do not install a compiler or build on the production server. Download the native
Linux `tar.gz`, or the Windows `zip`, from
[GitHub Releases](https://github.com/biszdevelopers/dev-coins/releases), verify
its SHA-256 checksum, and follow the [Server deployment](/DEPLOYMENT) runbook for
either PostgreSQL 18 or SQLite 3.

```bash
# Linux shell download, checksum, and extract
VERSION=v0.5.0
mkdir -p "/tmp/dcms-$VERSION" && cd "/tmp/dcms-$VERSION"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
tar -xzf dcms-linux-x86_64.tar.gz
```

```powershell
# Windows PowerShell download and extract
$Version = "v0.5.0"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip" -OutFile dcms-windows-x86_64.zip
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/SHA256SUMS" -OutFile SHA256SUMS
Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256
Expand-Archive -LiteralPath .\dcms-windows-x86_64.zip -DestinationPath C:\
```

`gh release download v0.5.0` and `wget` also work. Each archive contains
`share/dcms/migrations-postgres` and `share/dcms/migrations-sqlite`; point
`DCMS_MIGRATIONS_DIR` at the matching directory when running `--migrate`.
The build and release pipeline is documented in
[BUILDING.md](https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md).
The release workflows never connect to a server; installation and operation are
manual.

## License and status

DCMS is licensed under the Apache License 2.0. The license covers software and documentation in the repository; it does not grant permission to use club or project trademarks, and it does not make DevCoin a regulated or approved financial instrument.

No page on this site is a certification, audit result, or legal opinion. Verify the current source tree before relying on any status statement.

