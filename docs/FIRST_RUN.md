# First run and member bootstrap

This page is the complete first-run path: initial organization, first
administrator, council seats, normal members, roles, and the checks that prove
the deployment is usable. There are two paths; pick one.

| Path | Use it for | Accounts |
| --- | --- | --- |
| Development seed | Demos, UI work, test suites | Five demo accounts with published passwords |
| Production bootstrap | A real club, classroom, or pilot | Accounts you create, with passwords only you know |

Both paths need a server binary and an initialized database. On a production
server, the binary comes from a published release: the Linux `tar.gz` extracts
to `/opt/dcms/current/bin/dcms-server`, and the Windows `zip` extracts to a
directory such as `C:\dcms-windows-x86_64\bin\dcms-server.exe`; see
[Server deployment](DEPLOYMENT.md). On a development checkout, use
`./build/dev/dcms-server`. The examples below use `$DCMS_SERVER` for the server
binary. Set it to the path that matches your environment:

```bash
# Development checkout:
export DCMS_SERVER=./build/dev/dcms-server

# Linux release server:
# export DCMS_SERVER=/opt/dcms/current/bin/dcms-server
```

```powershell
# Windows release server (PowerShell):
# $env:DCMS_SERVER = "C:\dcms-windows-x86_64\bin\dcms-server.exe"
```

The development fast path is one command from the repository root:

```bash
make dev         # setup, local PostgreSQL, migrations, seed, build, and serve
```

The manual path exposes each step:

```bash
make setup       # .env with generated database password and MFA key
make db-init     # project-local PostgreSQL on DCMS_DB_PORT
make migrate     # apply the selected engine's migrations
make compile     # build/dev/dcms-server
```

If PostgreSQL is managed externally, skip `make db-init`, point
`DCMS_DATABASE_URL` at it, and run `make migrate`.

### SQLite variant

SQLite needs no cluster, password, or database service:

```bash
export DCMS_DATABASE_PATH="$PWD/runtime-data/dcms.db"
export DCMS_MIGRATIONS_DIR="$PWD/database/migrations-sqlite"
export DCMS_MFA_KEY="$(openssl rand -hex 32)"   # keep this value
make compile
./build/dev/dcms-server --migrate   # database/migrations-sqlite
./build/dev/dcms-server --seed-dev  # demo data only
./build/dev/dcms-server
```

A release archive already ships both migration sets under
`share/dcms/migrations-postgres` and `share/dcms/migrations-sqlite`; set
`DCMS_MIGRATIONS_DIR` to the engine directory you use.

Keep `DCMS_MFA_KEY` stable: rotating it invalidates MFA enrollments. Back up
with `sqlite3 runtime-data/dcms.db "VACUUM INTO 'dcms-backup.db'"`.

## Path A: development demo

```bash
make seed
make run
```

`make seed` refuses to run when `DCMS_ENV=production`. It creates the
`developers-club` organization, treasury and control wallets, genesis
allocations, a bounty, a market, an asset, and an auction. It prints the demo
passwords; the accounts are:

| Username | Password | Roles |
| --- | --- | --- |
| `admin` | `ChangeMe!Admin1` | ADMIN, DMC_MEMBER, MARKET_ADMIN, BOUNTY_REVIEWER |
| `evaluator1` | `ChangeMe!Eval1` | DMC_MEMBER, EVALUATOR, BOUNTY_REVIEWER, AUDITOR |
| `evaluator2` | `ChangeMe!Eval2` | DMC_MEMBER, EVALUATOR, AUDITOR |
| `alice` | `ChangeMe!Alice1` | MEMBER |
| `bob` | `ChangeMe!Bob1` | MEMBER |

Open <http://127.0.0.1:8080/> and sign in as `admin`. Change every password and
enroll MFA before exposing a seeded database to anyone else. The seed is for
development; do not use it as a production bootstrap.

Reset the demo at any time:

```bash
make db-reset FORCE=1
make migrate seed
```

## Path B: production bootstrap

Path B uses a published release on a production host (Linux `tar.gz` or Windows
`zip`). The `make` and `pnpm` commands in Path A are development-only. On a
Linux release server, the binary is `/opt/dcms/current/bin/dcms-server`, the
runtime environment is `/etc/dcms/env`, and the first administrator is created
with the CLI. On Windows, use `bin\dcms-server.exe` from the extracted archive
and set `DCMS_DATABASE_PATH` (SQLite) or `DCMS_DATABASE_URL` (PostgreSQL) plus
the matching `share\dcms\migrations-<engine>` directory as shown in
[Server deployment](DEPLOYMENT.md#windows-deployment-zip). The TUI is available
only in a development checkout with Node.js and pnpm.

To run the CLI as the service user with the production environment:

```bash
sudo -u dcms bash
set -a
. /etc/dcms/env
set +a
export DCMS_SERVER=/opt/dcms/current/bin/dcms-server
```

Run the commands below in that shell, then `exit`. Do not expose the bootstrap
password in shell history on a shared host; use an interactive shell and unset
it when finished.

### 1. Choose the organization identity

Set these before the first bootstrap. They are read once when the organization
is created.

| Variable | Meaning | Example |
| --- | --- | --- |
| `DCMS_PUBLIC_ORG_SLUG` | URL-safe organization identifier; also selects the organization for public pages | `developers-club` |
| `DCMS_ORGANIZATION_NAME` | Human-readable name | `Developers Club` |

`DCMS_PUBLIC_ORG_SLUG` defaults to `dcms` and `DCMS_ORGANIZATION_NAME` defaults
to the slug. On a release server, put them in `/etc/dcms/env`. In a development
`.env`, spaces can break `make db-init`, so export a display name with spaces in
the shell instead.

### 2. Create the first administrator

The interactive way, in a development checkout:

```bash
make compile
pnpm run db:tui
```

Choose **Add administrator**, enter a username, display name, and a password of
at least 12 characters. The TUI hides the password and asks for confirmation.
It returns to the menu, so you can add more administrators in separate
interactions. On a release server, skip the TUI and use the CLI below; Node.js
and pnpm are not part of the release.

The scriptable way works in both environments. In the production shell,
`$DCMS_SERVER` is the release binary and the environment is already loaded:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
$DCMS_SERVER --add-admin admin "Club Administrator"
```

Development checkout (PowerShell):

```powershell
$env:DCMS_ADMIN_PASSWORD = 'a-long-unique-password'
.\build\dev\dcms-server.exe --add-admin admin "Club Administrator"
```

The command prints JSON with the organization slug and the granted roles. It
creates, if missing:

- the organization and `organization_settings` row;
- the `__treasury__` system member;
- `TREASURY`, `ESCROW`, `ISSUANCE_CONTROL`, and `RETIREMENT_CONTROL` wallets;
- the administrator's `MEMBER` wallet;
- an audited `MEMBER_CREATED` event.

Passwords are never printed, logged, or returned. Repeat `--add-admin` for each
additional administrator; each call is independent.

If more than one organization exists, set `DCMS_PUBLIC_ORG_SLUG` to choose the
target. The command refuses to guess.

### 3. Create the council seats

Governance needs a working council, not just an administrator. The initial
administrator has `DMC_MEMBER`, but a single voter cannot reach quorum. Create
at least two more seats with both `DMC_MEMBER` and `EVALUATOR`:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
$DCMS_SERVER --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR
$DCMS_SERVER --bootstrap-member evaluator2 "Evaluator Two" DMC_MEMBER,EVALUATOR
```

Three DMC seats allow a 2-of-3 decision. At least one participating evaluator is
required for quorum, so keep the `EVALUATOR` role on council seats. In a
development checkout, use **Add council / evaluator seat** in the TUI for the
same result.

Optional independent auditor (read-only financial and audit visibility):

```bash
$DCMS_SERVER --create-member auditor "Independent Auditor" AUDITOR,MEMBER
```

### 4. Start and sign in

```bash
sudo systemctl start dcms    # release server
make run                     # development checkout
```

Open <http://127.0.0.1:8080/>, sign in as the first administrator, then complete
these steps immediately:

1. **Change the password.** Account -> Security -> Change password. Use a
   password manager; the bootstrap password is one-time.
2. **Enroll MFA.** Account -> Security -> Enable MFA. Scan the secret with an
   authenticator, enter the six-digit code, and store the secret securely. The
   secret is shown only during enrollment.
3. **Repeat for every account.** Each administrator, evaluator, and member must
   change their password and enroll MFA.

Monetary and treasury actions require a verified MFA session. An administrator
without MFA can sign in and manage members, but cannot create or execute
monetary proposals, place treasury orders, or record asset movements. Once MFA
is enabled, changing the password also requires a fresh authenticator code, and
privileged member changes (role-granting creates, session revocation,
anonymisation, disclosures, and complaint resolution) require a verified MFA
session.

### 5. Create normal members

Interactive, in a development checkout:

```bash
pnpm run db:tui    # Add normal member
```

Scriptable, in either environment:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
$DCMS_SERVER --create-member alice "Alice Chen"
$DCMS_SERVER --create-member bob "Bob Ramos"
```

Each new member gets the `MEMBER` role, a member wallet, and the exactly-once
opening position of 200 DC and 300 earned XP. There is no email delivery: send
the initial password out of band, and require the member to change it and enrolll
MFA at first sign-in.

Administrators can also create members from the web UI under **Administration ->
Members**. That API deliberately limits grants to `MEMBER`, `MARKET_ADMIN`,
`BOUNTY_REVIEWER`, and `AUDITOR`. It cannot mint `DMC_MEMBER` or `EVALUATOR`;
those seats go through the CLI (or the TUI in a development checkout), which is
the controlled bootstrap path.

For self-service onboarding, issue a single-use invitation under
**Administration -> Member invitations**. Send the 64-character code to the
verified person out of band. The code works once, expires after the configured
hours, and grants the opening position when redeemed at **Redeem an
invitation** on the sign-in page.

If a member loses the password or authenticator, verify their identity and use
**Administration -> Issue a recovery code**. Recovery codes are single use,
expire after 5-1440 minutes, revoke existing sessions, and clear MFA when the
administrator selects that option. They never issue DC or XP a second time.

## Member and role management

In a development checkout, the TUI covers day-to-day member operations without
hand-written SQL. On a release server, use the CLI column; the TUI is not part of
the release.

| Task | TUI | CLI |
| --- | --- | --- |
| List members and roles | **List members** | `--list-members` |
| Add administrator | **Add administrator** | `--add-admin` |
| Add council seat | **Add council / evaluator seat** | `--bootstrap-member` with roles |
| Add normal member | **Add normal member** | `--create-member` |
| Add custom roles | **Add member with custom roles** | `--bootstrap-member` with roles |
| Replace roles | **Change member roles** | `--set-member-roles` |
| Suspend or reactivate | **Suspend or reactivate member** | `--set-member-status` |
| Reset a password | **Reset member password** | `--reset-member-password` |

These examples assume `$DCMS_SERVER` is set and, on a release server,
`/etc/dcms/env` is loaded as the service user. See the production shell above.

```bash
$DCMS_SERVER --list-members
$DCMS_SERVER --set-member-roles alice AUDITOR,MEMBER
$DCMS_SERVER --set-member-status alice SUSPENDED
$DCMS_SERVER --set-member-status alice ACTIVE
$DCMS_SERVER --reset-member-password alice
```

`--reset-member-password` revokes every active session for that member.
Suspension also revokes sessions. The last active `ADMIN` cannot be suspended
or demoted; create the replacement administrator first.

### Role reference

| Role | Purpose | Web member API | TUI / CLI |
| --- | --- | --- | --- |
| `ADMIN` | Membership and operational administration | No | Yes |
| `DMC_MEMBER` | Council voter; opens proposals | No | Yes |
| `EVALUATOR` | Evaluator and audit reviewer; required for quorum | No | Yes |
| `MARKET_ADMIN` | Marketplace moderation | Yes | Yes |
| `BOUNTY_REVIEWER` | Submission reviewer | Yes | Yes |
| `AUDITOR` | Read-only financial and audit history | Yes | Yes |
| `MEMBER` | Ordinary member | Yes (always) | Yes |

Roles are additive. A council seat usually has `DMC_MEMBER,EVALUATOR`; an
administrator preset is `ADMIN,DMC_MEMBER,MARKET_ADMIN,BOUNTY_REVIEWER`.

## First economic action

A fresh production organization has no DevCoin supply. After the three council
seats exist and at least two members have MFA:

1. Sign in as a `DMC_MEMBER` and open **Governance**.
2. Create an issuance proposal with a category, amount, recipient wallet, and
   rationale. The system records the required financial-impact fields.
3. Have at least two council members vote, including one `EVALUATOR`.
4. Execute the approved proposal. The ledger posts the issuance and the audit
   chain records it.

Until then, `/api/v1/reports/supply` reports zero and member wallets are empty.
That is correct, not a failure.

## Verify the deployment

Run these checks after the first bootstrap. On a release server, run the CLI
command in the production shell with `/etc/dcms/env` loaded:

```bash
curl -fsS http://127.0.0.1:8080/api/v1/health
$DCMS_SERVER --list-members
```

In the browser, as an administrator:

1. `/` loads and the public statistics render.
2. Sign in, change the password, and enroll MFA.
3. **Utilities -> Members** lists every account and its roles.
4. **Governance** shows three DMC members and at least two evaluators.
5. `GET /api/v1/audit/verify` returns `"valid": true` (requires a DMC,
   evaluator, auditor, or admin session).
6. An ordinary member can see their wallet; a transfer succeeds once the payer
   has DC.
7. Sign out and confirm the session cookie no longer accesses the API.

The full automated checks are:

```bash
make test          # CTest
make smoke         # API smoke suite (seeded database)
make extended      # extended integration suite (seeded database)
make e2e           # Playwright
```

The smoke and extended suites mutate data; use a seeded development database,
not the production one.

## Troubleshooting

| Symptom | Cause | Fix |
| --- | --- | --- |
| `DCMS_ADMIN_PASSWORD is not set` | CLI needs a password source | Export a 12+ character password, or use the TUI in a development checkout |
| Release binary not found | Wrong path | Use `/opt/dcms/current/bin/dcms-server`; install the release if it is missing |
| `error while loading shared libraries` | Runtime package missing | Run the release `verify-runtime.sh` and install the packages from `RUNTIME-DEPENDENCIES.txt` |
| Windows zip fails `verify-runtime.cmd` | Extracted without the bundled `bin\*.dll` files | Re-extract the whole `dcms-windows-x86_64.zip`; do not copy only `dcms-server.exe` |
| `DCMS_MIGRATIONS_DIR` points at a missing directory | Release install left the default relative path | Set it to `share\dcms\migrations-sqlite` or `share\dcms\migrations-postgres` inside the extracted release |
| `GLIBC_2.39 not found` | Server is older than Ubuntu 24.04 | Use Ubuntu 24.04 or newer; do not copy the binary to an older host |
| Service exits immediately | Environment, database, or systemd path | Read `journalctl -u dcms`; check `/etc/dcms/env` and the runtime manifest |
| `password authentication failed` | Role, password, or `pg_hba.conf` | Test the URL with `psql`; use the runtime role for the service and the owner role only for migrations |
| `username already exists in this organisation` | Duplicate username | Pick another name, or reset the existing account |
| `cannot suspend the last active administrator` | Safety guard | Create or reactivate another administrator first |
| `cannot remove ADMIN from the last active administrator` | Safety guard | Grant `ADMIN` to another account first |
| `multiple organisations exist; set DCMS_PUBLIC_ORG_SLUG` | Ambiguous target | Set the slug in `.env` |
| `member not found` | Username typo or wrong organization | Check `--list-members` and `DCMS_PUBLIC_ORG_SLUG` |
| TUI says the database is unavailable | Cluster down or wrong `DCMS_DATABASE_URL` | `make db-status`, then `make db-start` |
| `MFA_REQUIRED` during a monetary action | Session has no verified MFA | Enroll MFA and sign in again |
| Everyone is locked out | No usable administrator remains | Use the TUI/CLI on the database host to add or reactivate one |

The TUI and these CLI commands run with database credentials and therefore have
full administrative power. Restrict shell access to the deployment host, run
them as the service user, and never expose the database port publicly. Release
installation, systemd, proxy, upgrade, and recovery failures are covered in
[Server deployment](DEPLOYMENT.md).
