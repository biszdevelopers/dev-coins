# First run and member bootstrap

This page is the complete first-run path: initial organisation, first
administrator, council seats, normal members, roles, and the checks that prove
the deployment is usable. There are two paths; pick one.

| Path | Use it for | Accounts |
| --- | --- | --- |
| Development seed | Demos, UI work, test suites | Five demo accounts with published passwords |
| Production bootstrap | A real club, classroom, or pilot | Accounts you create, with passwords only you know |

Both paths need a built server and an initialised database. From the repository
root, the fast path is one command:

```bash
make dev         # setup, local PostgreSQL, migrations, seed, build, and serve
```

The manual path exposes each step:

```bash
make setup       # .env with generated database password and MFA key
make db-init     # project-local PostgreSQL on DCMS_DB_PORT
make migrate     # database/migrations
make compile     # build/dev/dcms-server
```

If PostgreSQL is managed externally, skip `make db-init`, point
`DCMS_DATABASE_URL` at it, and run `make migrate`.

## Path A: development demo

```bash
make seed
make run
```

`make seed` refuses to run when `DCMS_ENV=production`. It creates the
`developers-club` organisation, treasury and control wallets, genesis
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
enrol MFA before exposing a seeded database to anyone else. The seed is for
development; do not use it as a production bootstrap.

Reset the demo at any time:

```bash
make db-reset FORCE=1
make migrate seed
```

## Path B: production bootstrap

### 1. Choose the organisation identity

Set these before the first bootstrap. They are read once when the organisation
is created.

| Variable | Meaning | Example |
| --- | --- | --- |
| `DCMS_PUBLIC_ORG_SLUG` | URL-safe organisation identifier; also selects the organisation for public pages | `developers-club` |
| `DCMS_ORGANIZATION_NAME` | Human-readable name | `Developers' Club` |

`DCMS_PUBLIC_ORG_SLUG` defaults to `dcms` and `DCMS_ORGANIZATION_NAME` defaults
to the slug. Prefer storing the slug in `.env`. If the display name contains
spaces, export `DCMS_ORGANIZATION_NAME` in the shell for the bootstrap command;
`make db-init` sources `.env`, so `.env` values must stay free of spaces.

### 2. Create the first administrator

The interactive way, from the repository root:

```bash
make compile
pnpm run db:tui
```

Choose **Add administrator**, enter a username, display name, and a password of
at least 12 characters. The TUI hides the password and asks for confirmation.
It returns to the menu, so you can add more administrators in separate
interactions.

The scriptable way:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
./build/dev/dcms-server --add-admin admin "Club Administrator"
```

PowerShell:

```powershell
$env:DCMS_ADMIN_PASSWORD = 'a-long-unique-password'
.\build\dev\dcms-server.exe --add-admin admin "Club Administrator"
```

The command prints JSON with the organisation slug and the granted roles. It
creates, if missing:

- the organisation and `organization_settings` row;
- the `__treasury__` system member;
- `TREASURY`, `ESCROW`, `ISSUANCE_CONTROL`, and `RETIREMENT_CONTROL` wallets;
- the administrator's `MEMBER` wallet;
- an audited `MEMBER_CREATED` event.

Passwords are never printed, logged, or returned. Repeat `--add-admin` for each
additional administrator; each call is independent.

If more than one organisation exists, set `DCMS_PUBLIC_ORG_SLUG` to choose the
target. The command refuses to guess.

### 3. Create the council seats

Governance needs a working council, not just an administrator. The initial
administrator has `DMC_MEMBER`, but a single voter cannot reach quorum. Create
at least two more seats with both `DMC_MEMBER` and `EVALUATOR`:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
./build/dev/dcms-server --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR
./build/dev/dcms-server --bootstrap-member evaluator2 "Evaluator Two" DMC_MEMBER,EVALUATOR
```

Three DMC seats allow a 2-of-3 decision. At least one participating evaluator is
required for quorum, so keep the `EVALUATOR` role on council seats. In the TUI,
use **Add council / evaluator seat** for the same result.

Optional independent auditor (read-only financial and audit visibility):

```bash
./build/dev/dcms-server --create-member auditor "Independent Auditor" AUDITOR,MEMBER
```

### 4. Start and sign in

```bash
make run
```

Open <http://127.0.0.1:8080/>, sign in as the first administrator, then complete
these steps immediately:

1. **Change the password.** Account -> Security -> Change password. Use a
   password manager; the bootstrap password is one-time.
2. **Enrol MFA.** Account -> Security -> Enable MFA. Scan the secret with an
   authenticator, enter the six-digit code, and store the secret securely. The
   secret is shown only during enrolment.
3. **Repeat for every account.** Each administrator, evaluator, and member must
   change their password and enrol MFA.

Monetary and treasury actions require a verified MFA session. An administrator
without MFA can sign in and manage members, but cannot create or execute
monetary proposals, place treasury orders, or record asset movements. Once MFA
is enabled, changing the password also requires a fresh authenticator code, and
privileged member changes (role-granting creates, session revocation,
anonymisation, disclosures, and complaint resolution) require a verified MFA
session.

### 5. Create normal members

Interactive:

```bash
pnpm run db:tui    # Add normal member
```

Scriptable:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-password'
./build/dev/dcms-server --create-member alice "Alice Chen"
./build/dev/dcms-server --create-member bob "Bob Ramos"
```

Each new member gets the `MEMBER` role, a member wallet, and the exactly-once
opening position of 200 DC and 300 earned XP. There is no email delivery: send
the initial password out of band, and require the member to change it and enrol
MFA at first sign-in.

Administrators can also create members from the web UI under **Administration ->
Members**. That API deliberately limits grants to `MEMBER`, `MARKET_ADMIN`,
`BOUNTY_REVIEWER`, and `AUDITOR`. It cannot mint `DMC_MEMBER` or `EVALUATOR`;
those seats go through the TUI or CLI, which is the controlled bootstrap path.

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

The TUI covers day-to-day member operations without hand-written SQL:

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

Examples:

```bash
./build/dev/dcms-server --list-members
./build/dev/dcms-server --set-member-roles alice AUDITOR,MEMBER
./build/dev/dcms-server --set-member-status alice SUSPENDED
./build/dev/dcms-server --set-member-status alice ACTIVE
./build/dev/dcms-server --reset-member-password alice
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

A fresh production organisation has no DevCoin supply. After the three council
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

Run these checks after the first bootstrap:

```bash
curl -fsS http://127.0.0.1:8080/api/v1/health
./build/dev/dcms-server --list-members
```

In the browser, as an administrator:

1. `/` loads and the public statistics render.
2. Sign in, change the password, and enrol MFA.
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
| `DCMS_ADMIN_PASSWORD is not set` | CLI needs a password source | Export a 12+ character password, or use `pnpm run db:tui` |
| Server binary not found (TUI) | Nothing built yet | `make compile` |
| `username already exists in this organisation` | Duplicate username | Pick another name, or reset the existing account |
| `cannot suspend the last active administrator` | Safety guard | Create or reactivate another administrator first |
| `cannot remove ADMIN from the last active administrator` | Safety guard | Grant `ADMIN` to another account first |
| `multiple organisations exist; set DCMS_PUBLIC_ORG_SLUG` | Ambiguous target | Set the slug in `.env` |
| `member not found` | Username typo or wrong organisation | Check `--list-members` and `DCMS_PUBLIC_ORG_SLUG` |
| TUI says the database is unavailable | Cluster down or wrong `DCMS_DATABASE_URL` | `make db-status`, then `make db-start` |
| `MFA_REQUIRED` during a monetary action | Session has no verified MFA | Enrol MFA and sign in again |
| Everyone is locked out | No usable administrator remains | Use the TUI/CLI on the database host to add or reactivate one |

The TUI and these CLI commands run with database credentials and therefore have
full administrative power. Restrict shell access to the deployment host, run
them as the service user, and never expose the database port publicly.
