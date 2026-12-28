# Server deployment

This is the operator runbook for installing a published DCMS release on a
server: the Linux `tar.gz` on Ubuntu 24.04 or the Windows `zip` on Windows
10/11. It starts at the GitHub Release, not at a compiler. Both artifacts
contain the same server, which supports PostgreSQL 18 and SQLite 3. The build
and release pipeline is documented in
[BUILDING.md](https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md).
The readiness checklist is in
[operations/DEPLOYMENT_READINESS.md](operations/DEPLOYMENT_READINESS.md).

This guide covers a self-hosted pilot on a single host. It is not a
certification and does not replace a security, privacy, legal, or tax review.
Read [SECURITY.md](https://github.com/biszdevelopers/dev-coins/blob/main/SECURITY.md)
and the [threat model](security/THREAT_MODEL.md) before exposing the service.

## 1. Supported target and deployment boundary

| Item | Requirement |
|---|---|
| Operating system | Ubuntu 24.04 LTS, x86-64, glibc 2.39 or newer for the Linux archive. Windows 10 or 11 x86-64 for the Windows archive. |
| Architecture | x86-64 only. The artifacts are named `dcms-linux-x86_64.tar.gz` and `dcms-windows-x86_64.zip`. |
| Application server | One `dcms-server` process per database. |
| Database | PostgreSQL 18 on the same host or a private network, or SQLite 3 for a single-node deployment. |
| Reverse proxy | nginx, Caddy, IIS, or an equivalent TLS terminator. |
| Service manager | systemd on Linux; NSSM or Task Scheduler on Windows. |
| Runtime packages | The exact list in the release's `RUNTIME-DEPENDENCIES.txt`. |

The Linux release is dynamically linked to glibc, libpq, libsqlite3, OpenSSL,
libsodium, jsoncpp, libuuid, zlib, brotli, and c-ares. Drogon and trantor are
linked statically. It is not a fully static binary. The Windows release bundles
every non-system DLL in `bin/` and needs only Windows 10/11 with the Universal
C Runtime; MSYS2 and the MinGW toolchain are not required on the target machine.

Ubuntu 22.04 and older are not supported because their glibc is older than the
release target. Debian 13 or another distribution with glibc 2.39 or newer may
work, but its package names and systemd defaults differ. Test it before using
it for real data.

There is no automated production deployment. GitHub Actions builds, tests, and
publishes the artifacts for both operating systems; it never connects to the
server, never runs SSH, and never receives production credentials. Downloading,
transferring, installing, migrating, and starting the service are manual actions.

## 2. What the release contains

```text
dcms-linux-x86_64/
  bin/dcms-server
  share/dcms/frontend/
  share/dcms/frontend/guide/
  share/dcms/frontend/docs/
  share/dcms/guide-admin/
  share/dcms/migrations-postgres/
  share/dcms/migrations-sqlite/
  share/dcms/content/
  share/dcms/scripts/transfer-db.py
  BUILD-INFO.txt
  RUNTIME-DEPENDENCIES.txt
  verify-runtime.sh

dcms-windows-x86_64/
  bin/dcms-server.exe
  bin/*.dll
  share/dcms/frontend/
  share/dcms/frontend/guide/
  share/dcms/frontend/docs/
  share/dcms/guide-admin/
  share/dcms/migrations-postgres/
  share/dcms/migrations-sqlite/
  share/dcms/content/
  share/dcms/scripts/transfer-db.py
  BUILD-INFO.txt
  RUNTIME-DEPENDENCIES.txt
  verify-runtime.cmd
```

- `bin/dcms-server` (or `bin/dcms-server.exe`) is the production executable.
  The simulator and test binaries are not included.
- `share/dcms/frontend` is the built ES5 frontend. Node.js and pnpm are not
  required on the server. It contains the ES5 member guide and demo media under
  `/guide/` and the bundled reference documentation under `/docs/`.
- `share/dcms/guide-admin` is the staff-only guide and demo media. It sits
  beside `frontend/` and is served only after server-side role checks at
  `/guide/admin/`. Set `DCMS_ADMIN_GUIDE_DIR` if you relocate it. Production
  startup fails if the public guide, bundled docs, or admin guide are missing.
- Admin password resets return a one-time temporary password and set
  `must_change_password`; members are required to choose a new password before
  using the rest of the application. Run migration `006_member_forced_password_change.sql`
  for your database engine before starting this release.
- `share/dcms/migrations-postgres` is the complete forward-only migration set
  for PostgreSQL; `share/dcms/migrations-sqlite` is the SQLite set. The server
  defaults to the repository paths `database/migrations-postgres` and
  `database/migrations-sqlite`; set `DCMS_MIGRATIONS_DIR` to the matching
  directory of the installed release.
- `share/dcms/content` contains the Build Lab and Atlas content.
- `share/dcms/scripts/transfer-db.py` copies an existing database into a
  freshly migrated destination; it requires Python 3 and `psql` on the host.
- `BUILD-INFO.txt` records the release version, commit, build host, compiler,
  C++ standard, database backends, and build configuration.
- `RUNTIME-DEPENDENCIES.txt` records every shared library on Linux (and its
  Ubuntu package and install command), or every bundled DLL on Windows.
- `verify-runtime.sh` / `verify-runtime.cmd` checks the packaged binary starts
  with its libraries resolved.

Get releases from:

```text
https://github.com/biszdevelopers/dev-coins/releases
```

Use a released tag, not the latest `main` commit. Record the tag and commit from
`BUILD-INFO.txt` in the deployment log.

## Quick start

This is the shortest Linux server path. Each step links to the detailed section
below. The same release page also carries `dcms-windows-x86_64.zip`; see
[Windows deployment (zip)](#windows-deployment-zip) for its commands.

Download and verify from a shell (choose `gh`, `curl`, or `wget`; this example
uses `curl`):

```bash
VERSION=v0.5.0
mkdir -p "/tmp/dcms-$VERSION"
curl -fL -o "/tmp/dcms-$VERSION/dcms-linux-x86_64.tar.gz" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -o "/tmp/dcms-$VERSION/dcms-linux-x86_64.tar.gz.sha256" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
cd "/tmp/dcms-$VERSION"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
```

```bash
# GitHub CLI alternative:
gh release download "$VERSION" --repo biszdevelopers/dev-coins \
  --pattern 'dcms-linux-x86_64.tar.gz*' --dir "/tmp/dcms-$VERSION"
# wget alternative:
wget -q -O "dcms-linux-x86_64.tar.gz" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
wget -q -O "dcms-linux-x86_64.tar.gz.sha256" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
```

Install under a versioned prefix:

```bash
VERSION=v0.5.0
RELEASE_DIR="/opt/dcms/releases/$VERSION"
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases "$RELEASE_DIR"
sudo tar -xzf dcms-linux-x86_64.tar.gz --strip-components=1 -C "$RELEASE_DIR"
sudo chown -R root:root "$RELEASE_DIR"
sudo chmod 0755 "$RELEASE_DIR/bin/dcms-server" "$RELEASE_DIR/verify-runtime.sh"
"$RELEASE_DIR/verify-runtime.sh"
"$RELEASE_DIR/bin/dcms-server" --help
sudo ln -sfn "$RELEASE_DIR" /opt/dcms/current
```

Then follow these sections in order:

1. [Prepare the server](#_3-prepare-the-server), including PostgreSQL 18 or SQLite
   and the runtime packages.
2. [Create the database and roles](#_4-create-the-database-and-roles) when using
   PostgreSQL; SQLite needs only a writable database file.
3. [Configure the service](#_6-configure-the-service) and create
   `/etc/dcms/env`, plus `/etc/dcms/migrate.env` and `/etc/dcms/backup.env` for
   PostgreSQL.
4. [Apply migrations and grants](#_7-apply-migrations-and-grants) with
   `DCMS_MIGRATIONS_DIR` pointing at the engine's directory.
5. [Bootstrap the first administrator and council](#_8-bootstrap-the-first-administrator-and-council).
6. [Install and start the systemd service](#_9-install-the-systemd-service).
7. [Put TLS in front of the service](#_10-put-tls-in-front-of-the-service).
8. [Run the verification checklist](#_11-verification-checklist).

Do not start the service before migrations and the first administrator are
complete. The workflow never performs these steps remotely.

## SQLite quick start (single node)

SQLite removes the database service entirely. Skip sections 3.3 and 4. Create
the service account, directories, and environment file from sections 3.2 and 6,
and install the release from section 5. On a fresh server:

```bash
id -u dcms >/dev/null 2>&1 || sudo useradd --system --home-dir /var/lib/dcms \
  --shell /usr/sbin/nologin --user-group dcms
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases
sudo install -d -o dcms -g dcms -m 0750 /var/lib/dcms /var/lib/dcms/runtime-data
sudo install -d -o dcms -g dcms -m 0750 /var/backups/dcms
sudo install -d -o root -g dcms -m 0750 /etc/dcms
sudo test -f /etc/dcms/env || \
  sudo install -m 0640 -o root -g dcms /dev/null /etc/dcms/env
sudoedit /etc/dcms/env
```

Use these values in `/etc/dcms/env` together with the production values from
section 6 (`DCMS_ENV=production`, `DCMS_COOKIE_SECURE=true`, and a generated
`DCMS_MFA_KEY`):

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_MFA_KEY=<64 hexadecimal characters from openssl rand -hex 32>
DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-sqlite
DCMS_STATIC_DIR=/opt/dcms/current/share/dcms/frontend
DCMS_CONTENT_DIR=/opt/dcms/current/share/dcms/content
DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
DCMS_PUBLIC_ORG_SLUG=developers-club
```

Apply migrations as the service user with `/etc/dcms/env` loaded, then
bootstrap the first administrator from the same loaded environment and start the
service as usual:

```bash
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/env
  set +a
  /opt/dcms/current/bin/dcms-server --migrate
'
```

The server opens SQLite in WAL mode with foreign keys enabled and
`synchronous=FULL` by default; `DCMS_SQLITE_SYNCHRONOUS=NORMAL` trades
power-loss durability of the last commits for speed when that is acceptable.
Keep the database on a local disk, not NFS or SMB. Back up with
`sudo -u dcms sqlite3 /var/lib/dcms/dcms.db "VACUUM INTO '/var/backups/dcms/dcms-$(date -u +%Y%m%dT%H%M%SZ).db'"`.
PostgreSQL remains the right choice when several processes must write or when
the database must live on a separate host.

## Windows deployment (zip)

The Windows archive is self-contained for Windows 10/11 x86-64. Download it
with PowerShell `Invoke-WebRequest`, `curl.exe`, or `gh`:

```powershell
$Version = "v0.5.0"
$Dir = Join-Path $env:TEMP "dcms-$Version"
New-Item -ItemType Directory -Force $Dir | Out-Null
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip" -OutFile "$Dir\dcms-windows-x86_64.zip"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip.sha256" -OutFile "$Dir\dcms-windows-x86_64.zip.sha256"
```

Compare the hash printed by `Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256`
with the value in `dcms-windows-x86_64.zip.sha256`, then extract and inspect:

```powershell
Expand-Archive -LiteralPath .\dcms-windows-x86_64.zip -DestinationPath C:\
C:\dcms-windows-x86_64\verify-runtime.cmd
type C:\dcms-windows-x86_64\BUILD-INFO.txt
type C:\dcms-windows-x86_64\RUNTIME-DEPENDENCIES.txt
```

Run with SQLite (create `data` first, and keep the generated key stable):

```powershell
cd C:\dcms-windows-x86_64
$root = (Get-Location).Path
New-Item -ItemType Directory -Force "$root\data" | Out-Null
$bytes = New-Object byte[] 32
[System.Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
$env:DCMS_MFA_KEY = ($bytes | ForEach-Object { $_.ToString('x2') }) -join ''
$env:DCMS_DATABASE_PATH = "$root\data\dcms.db"
$env:DCMS_MIGRATIONS_DIR = "$root\share\dcms\migrations-sqlite"
$env:DCMS_STATIC_DIR = "$root\share\dcms\frontend"
$env:DCMS_CONTENT_DIR = "$root\share\dcms\content"
.\bin\dcms-server.exe --migrate
$env:DCMS_ADMIN_PASSWORD = '<a-long-unique-password>'
.\bin\dcms-server.exe --add-admin admin "Administrator"
.\bin\dcms-server.exe
```

For PostgreSQL, create the database and run the same commands with:

```powershell
$env:DCMS_DATABASE_URL = "postgresql://dcms:secret@127.0.0.1:5432/dcms"
$env:DCMS_MIGRATIONS_DIR = "$root\share\dcms\migrations-postgres"
Remove-Item Env:DCMS_DATABASE_PATH -ErrorAction SilentlyContinue
```

Windows does not include a service wrapper. For a persistent service, register
`bin\dcms-server.exe` with NSSM or Task Scheduler under a dedicated account with
access to the install directory and `DCMS_EVIDENCE_ROOT`, and put a
TLS-terminating reverse proxy (Caddy, IIS, or nginx) in front. Set
`DCMS_ENV=production` and `DCMS_COOKIE_SECURE=true`; production ignores `.env`,
so provide variables through the service configuration. Back up SQLite with
`sqlite3` `VACUUM INTO` or by stopping the service and copying `data\dcms.db`
plus its `-wal` and `-shm` files; back up PostgreSQL with `pg_dump` custom format.
The release is not cryptographically signed; verify the checksum, review
`BUILD-INFO.txt`, and test the extracted package before copying real data.

### Moving an existing PostgreSQL database

The integer-keyed schema is a new lineage. To move a database created by the
previous UUID-keyed migrations, prepare an empty destination database with the
new migrations, then copy the old rows into it:

```bash
# 1a. SQLite destination: apply the new schema to an empty file.
DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db \
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-sqlite \
  /opt/dcms/current/bin/dcms-server --migrate
# 1b. PostgreSQL destination: apply the new schema to an empty database.
DCMS_DATABASE_URL="postgresql://dcms_owner:owner-secret@127.0.0.1:5432/dcms_new" \
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-postgres \
  /opt/dcms/current/bin/dcms-server --migrate
# 2. Copy rows, remapping UUID keys to integer identities.
# Use scripts/transfer-db.py from a repository checkout or the release copy at
# <prefix>/share/dcms/scripts/transfer-db.py.
python3 scripts/transfer-db.py \
  --from "postgresql://dcms:secret@old-host/dcms" \
  --to "postgresql://dcms_owner:owner-secret@127.0.0.1:5432/dcms_new"
# Or --to /var/lib/dcms/dcms.db for the SQLite destination.
```

- Versioned asset URLs require bumping `package.json` and the `?v=` query in
  `frontend/public/index.html` and `frontend/public/login.html` together on
  every release; browser tests check the three versions match.
- The source and destination must use the same `DCMS_MFA_KEY`, because MFA
  secrets are copied unchanged (the default audit snapshot signing key is
  derived from it). Keep the old database until the restored server has been
  verified.

The tool requires `psql`, refuses a destination that has not been migrated, and
refuses a destination that already contains application rows. It replaces
reference rows inserted by the migration with the mapped source rows, disables
projection triggers while copying so `xp_balances`, `wallets`, and other
derived tables are not double-counted, then re-enables the triggers and
validates foreign keys. It re-chains `audit_events` and updates `audit_heads`
for the new integer identities so `/api/v1/audit/verify` validates the migrated
history. Legacy `audit_snapshots` are copied as historical records but their
signatures cover the old UUID chain and no longer verify; create a fresh
snapshot after migration and archive the old one if needed.

Upgrade order: stop the old service, back up the old database, create and
migrate the empty destination, run `transfer-db.py` once, point the new server
at the destination, and verify login, `/api/v1/audit/verify`, and the audit
chain before switching traffic. Do not rerun the transfer against a destination
that already has data.

## 3. Prepare the server

### 3.1 Base operating system

Update the host and install the tools used by this runbook:

```bash
sudo apt-get update
sudo apt-get upgrade -y
sudo apt-get install -y ca-certificates curl gnupg tar gzip rsync sqlite3
sudo timedatectl set-ntp true
timedatectl status
uname -m
getconf GNU_LIBC_VERSION
```

`getconf GNU_LIBC_VERSION` must report 2.39 or newer.

### 3.2 Service account and directories

Create a locked system account. It owns the writable state and cannot log in
interactively:

```bash
sudo useradd --system --home-dir /var/lib/dcms \
  --shell /usr/sbin/nologin --user-group dcms
```

Create the release, configuration, state, and backup directories:

```bash
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases
sudo install -d -o dcms -g dcms -m 0750 /var/lib/dcms /var/lib/dcms/runtime-data
sudo install -d -o dcms -g dcms -m 0750 /var/backups/dcms
sudo install -d -o root -g dcms -m 0750 /etc/dcms
```

`/opt/dcms/releases` holds immutable versioned trees. `/opt/dcms/current` will
be a symlink to the active tree. `/var/lib/dcms` holds the evidence store and
optional audit anchor. `/etc/dcms` holds environment files and the grants file.

### 3.3 PostgreSQL 18

Install PostgreSQL 18 from the official PostgreSQL repository. Ubuntu 24.04's
archive version is older:

```bash
sudo install -d /usr/share/postgresql-common/pgdg
sudo curl -fsSL -o /usr/share/postgresql-common/pgdg/apt.postgresql.org.asc \
  https://www.postgresql.org/media/keys/ACCC4CF8.asc
. /etc/os-release
echo "deb [signed-by=/usr/share/postgresql-common/pgdg/apt.postgresql.org.asc] https://apt.postgresql.org/pub/repos/apt ${VERSION_CODENAME}-pgdg main" \
  | sudo tee /etc/apt/sources.list.d/pgdg.list >/dev/null
sudo apt-get update
sudo apt-get install -y postgresql-18 postgresql-client-18
sudo systemctl enable --now postgresql
sudo -u postgres psql -tAc "SELECT version();"
```

The application host also needs `postgresql-client-18` for `psql`, `pg_dump`,
and `pg_restore`. The runtime artifact does not include those tools.

If PostgreSQL runs on another host, skip the local server install but keep the
client tools. Point `DCMS_DATABASE_URL` at the private database address, use TLS
for the connection, and restrict the database port to the application host.
Never expose PostgreSQL directly to the internet.

### 3.4 DNS, firewall, and time

Plan a DNS name such as `dcms.example.edu` and a TLS certificate before the
first public start. Open only SSH, HTTP, and HTTPS:

```bash
sudo ufw default deny incoming
sudo ufw default allow outgoing
sudo ufw allow OpenSSH
sudo ufw allow 80/tcp
sudo ufw allow 443/tcp
sudo ufw enable
sudo ufw status verbose
```

Keep `DCMS_LISTEN_ADDRESS=127.0.0.1` and PostgreSQL on loopback. If the database
is remote, allow PostgreSQL only from the application host on a private network.
Use NTP; TOTP validation depends on the host clock.

## 4. Create the database and roles

Use separate roles for schema ownership, runtime, and backup. Use a password
manager, generate unique passwords, and avoid pasting real passwords into a
shared shell history. Run the following as the PostgreSQL superuser:

```bash
sudo -u postgres psql <<'SQL'
CREATE ROLE dcms_owner LOGIN PASSWORD 'replace-owner-password';
CREATE ROLE dcms_runtime LOGIN PASSWORD 'replace-runtime-password';
CREATE ROLE dcms_backup LOGIN PASSWORD 'replace-backup-password';
CREATE DATABASE dcms OWNER dcms_owner;
GRANT pg_read_all_data TO dcms_backup;
SQL
```

`dcms_owner` owns the schema and tables and runs migrations. `dcms_runtime` is
the server's least-privilege role; it never owns a table. `dcms_backup` has
read-only access for dumps.

Confirm the connection rules. The Debian/Ubuntu default uses `scram-sha-256`
for TCP connections:

```bash
sudo grep -E '^(local|host)' /etc/postgresql/18/main/pg_hba.conf
```

If the file contains `trust` for a network path, change it to `scram-sha-256`
and reload PostgreSQL. Do not expose PostgreSQL beyond the private interface.

Create `/etc/dcms/grants.sql` with the runtime grants:

```sql
\connect dcms

REVOKE CREATE ON SCHEMA public FROM PUBLIC;
GRANT USAGE ON SCHEMA public TO dcms_runtime, dcms_backup;
GRANT SELECT, INSERT, UPDATE, DELETE ON ALL TABLES IN SCHEMA public TO dcms_runtime;
GRANT USAGE, SELECT ON ALL SEQUENCES IN SCHEMA public TO dcms_runtime;
GRANT EXECUTE ON ALL FUNCTIONS IN SCHEMA public TO dcms_runtime;
GRANT SELECT ON ALL TABLES IN SCHEMA public TO dcms_backup;
GRANT SELECT ON ALL SEQUENCES IN SCHEMA public TO dcms_backup;

ALTER DEFAULT PRIVILEGES FOR ROLE dcms_owner IN SCHEMA public
  GRANT SELECT, INSERT, UPDATE, DELETE ON TABLES TO dcms_runtime;
ALTER DEFAULT PRIVILEGES FOR ROLE dcms_owner IN SCHEMA public
  GRANT USAGE, SELECT ON SEQUENCES TO dcms_runtime;
ALTER DEFAULT PRIVILEGES FOR ROLE dcms_owner IN SCHEMA public
  GRANT EXECUTE ON FUNCTIONS TO dcms_runtime;

-- These records are append-only. The runtime role may add rows, never edit or
-- remove them.
REVOKE UPDATE, DELETE ON
  audit_events, audit_snapshots, ledger_entries, ledger_transactions,
  trades, governance_votes, reward_grants, asset_valuations,
  index_snapshots, disclosures
  FROM dcms_runtime;
```

Run it after migrations, and rerun it after every upgrade that adds tables,
sequences, or history tables:

```bash
sudo -u postgres psql -d dcms -f /etc/dcms/grants.sql
sudo chmod 0644 /etc/dcms/grants.sql
```

The `REVOKE` list mirrors the append-only records enforced by the database
triggers. If a future migration adds a new append-only table, add it to this
file before exposing the release.

## 5. Download, verify, and install the Linux release

Set the version you are installing. The examples use `v0.5.0`; replace it with
the release you intend to run.

```bash
VERSION=v0.5.0
RELEASE_DIR="/opt/dcms/releases/$VERSION"
mkdir -p "/tmp/dcms-$VERSION"
curl -fL -o "/tmp/dcms-$VERSION/dcms-linux-x86_64.tar.gz" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -o "/tmp/dcms-$VERSION/dcms-linux-x86_64.tar.gz.sha256" \
  "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
cd "/tmp/dcms-$VERSION"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
```

`gh release download "$VERSION" --pattern 'dcms-linux-x86_64.tar.gz*' --dir "/tmp/dcms-$VERSION"`
and `wget` work too. The browser download links on the release page also work,
and the same release publishes `dcms-windows-x86_64.zip` for Windows. Inspect
the archive contents:

```bash
tar -tzf dcms-linux-x86_64.tar.gz | head
```

The checksum proves that the archive matches the checksum file. It is not a
digital signature. Download from the expected GitHub repository and review the
release tag and commit before trusting the pair.

Install into a versioned directory. The archive root is
`dcms-linux-x86_64/`, so strip one component:

```bash
sudo install -d -o root -g root -m 0755 "$RELEASE_DIR"
sudo tar -xzf dcms-linux-x86_64.tar.gz \
  --strip-components=1 -C "$RELEASE_DIR"
sudo chown -R root:root "$RELEASE_DIR"
sudo find "$RELEASE_DIR" -type d -exec chmod 0755 {} +
sudo find "$RELEASE_DIR" -type f -exec chmod 0644 {} +
sudo chmod 0755 "$RELEASE_DIR/bin/dcms-server" "$RELEASE_DIR/verify-runtime.sh"
```

Read the build metadata and install the runtime packages:

```bash
cat "$RELEASE_DIR/BUILD-INFO.txt"
cat "$RELEASE_DIR/RUNTIME-DEPENDENCIES.txt"
```

`RUNTIME-DEPENDENCIES.txt` contains a line beginning with
`sudo apt-get install -y`. Run that line on the server. It lists only runtime
packages; CMake, Ninja, compilers, and Drogon headers are not required.

Verify the binary before switching the live symlink:

```bash
"$RELEASE_DIR/verify-runtime.sh"
"$RELEASE_DIR/bin/dcms-server" --help
```

Activate the release for the first time:

```bash
sudo ln -sfn "$RELEASE_DIR" /opt/dcms/current
readlink -f /opt/dcms/current
```

If `/opt/dcms/current` already exists as a directory from a hand-built install,
move it aside first. The symlink is the only mutable pointer. Keep every release
directory until the new release has passed verification and the
backup/rollback window has closed.

## 6. Configure the service

Production reads environment variables from the systemd `EnvironmentFile`, not
from a repository `.env`. Values are literal: no quotes, no shell expansion, no
spaces around `=`.

Create the runtime environment file:

```bash
sudo install -m 0640 -o root -g dcms /dev/null /etc/dcms/env
sudoedit /etc/dcms/env
```

Example:

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_DATABASE_URL=postgresql://dcms_runtime:replace-runtime-password@127.0.0.1:5432/dcms
DCMS_MFA_KEY=<64 hexadecimal characters from openssl rand -hex 32>
DCMS_AUDIT_SIGNING_KEY=<64 hexadecimal characters from a second openssl rand -hex 32>
DCMS_STATIC_DIR=/opt/dcms/current/share/dcms/frontend
DCMS_CONTENT_DIR=/opt/dcms/current/share/dcms/content
DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
DCMS_EVIDENCE_MAX_BYTES=20971520
DCMS_PUBLIC_ORG_SLUG=developers-club
DCMS_SESSION_TTL_HOURS=12
DCMS_DATABASE_POOL_SIZE=8
DCMS_HTTP_THREADS=0
DCMS_TRUST_PROXY=true
```

Generate the keys with:

```bash
openssl rand -hex 32
openssl rand -hex 32
```

Percent-encode reserved characters in the database password. Values are literal:
do not add quotes or shell expansion, and do not put spaces around `=`.

`DCMS_MFA_KEY` encrypts TOTP secrets. If it is lost or changed, existing MFA
enrollments cannot be decrypted and members must re-enroll. `DCMS_AUDIT_SIGNING_KEY`
is optional; when set, it signs new audit snapshots. Back up both keys with the
database backup. Do not put either key in shell history or source control.

`DCMS_TRUST_PROXY=true` is correct only when the reverse proxy overwrites
`X-Forwarded-For` with the real client address. If the proxy appends a chain
instead, keep it `false`; otherwise clients can spoof their apparent address.

Optional settings:

```dotenv
# Only if you have an installed scanner command that accepts a file path and
# exits non-zero when it detects something.
DCMS_EVIDENCE_SCANNER=/usr/local/bin/dcms-scan

# Optional append-only audit anchor. It must be writable by the service.
DCMS_AUDIT_ANCHOR_FILE=/var/lib/dcms/audit-anchor.log
```

Create the migration and backup environment files. They use the owner and
backup roles, not the runtime role:

```bash
sudo install -m 0640 -o root -g dcms /dev/null /etc/dcms/migrate.env
sudo install -m 0640 -o root -g dcms /dev/null /etc/dcms/backup.env
sudoedit /etc/dcms/migrate.env
sudoedit /etc/dcms/backup.env
```

```dotenv
# /etc/dcms/migrate.env
DCMS_DATABASE_URL=postgresql://dcms_owner:replace-owner-password@127.0.0.1:5432/dcms
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-postgres
```

```dotenv
# /etc/dcms/backup.env
DCMS_DATABASE_URL=postgresql://dcms_backup:replace-backup-password@127.0.0.1:5432/dcms
```

Verify the ownership and modes after editing:

```bash
sudo chown root:dcms /etc/dcms/env /etc/dcms/migrate.env /etc/dcms/backup.env
sudo chmod 0640 /etc/dcms/env /etc/dcms/migrate.env /etc/dcms/backup.env
sudo stat -c '%U:%G %a %n' /etc/dcms/env /etc/dcms/migrate.env /etc/dcms/backup.env
```

The runtime, migration, and backup roles must have different passwords. Keep
`/etc/dcms` at mode `0750` and the files at `0640`; only root and the `dcms`
group need access.

## 7. Apply migrations and grants

Stop the service if it is running, then run the migration runner as the service
user. The migration role is the only role that owns schema objects:

```bash
sudo systemctl stop dcms 2>/dev/null || true
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/migrate.env
  set +a
  DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-postgres \
    /opt/dcms/current/bin/dcms-server --migrate
'
sudo -u postgres psql -d dcms -f /etc/dcms/grants.sql
```

With SQLite there is no `/etc/dcms/migrate.env` or grants step. Load
`/etc/dcms/env` instead; it contains `DCMS_DATABASE_PATH` and
`DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-sqlite`:

```bash
sudo systemctl stop dcms 2>/dev/null || true
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/env
  set +a
  /opt/dcms/current/bin/dcms-server --migrate
'
```

The runner records each applied file in `schema_migrations`. Migrations are
forward-only. If a migration fails, stop, inspect the PostgreSQL log (or the
server output for SQLite) and the `dcms-server` output, and restore the
pre-upgrade backup before retrying. Do not edit an applied migration or delete
its `schema_migrations` row.

Do not run the server as `dcms_owner` or a PostgreSQL superuser. The runtime
role should be able to read and write application data and append history, but
not alter or remove history.

## 8. Bootstrap the first administrator and council

Do not seed a production database. Create the organization, first administrator,
and at least two council seats explicitly. The bootstrap commands talk directly
to PostgreSQL and do not need the HTTP listener.

The organization slug and name are read when the first organization is created.
Confirm they are in `/etc/dcms/env` before the first command:

```dotenv
DCMS_PUBLIC_ORG_SLUG=developers-club
DCMS_ORGANIZATION_NAME=Developers Club
```

Open a shell as the service user and load the runtime environment:

```bash
sudo -u dcms bash
set -a
. /etc/dcms/env
set +a
```

Set a one-time bootstrap password. It must be at least 12 characters:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-bootstrap-password'
/opt/dcms/current/bin/dcms-server --add-admin admin "Club Administrator"
/opt/dcms/current/bin/dcms-server --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR
/opt/dcms/current/bin/dcms-server --bootstrap-member evaluator2 "Evaluator Two" DMC_MEMBER,EVALUATOR
unset DCMS_ADMIN_PASSWORD
```

The first command creates, if missing:

- the organization and its settings row;
- the `__treasury__` system member;
- the `TREASURY`, `ESCROW`, `ISSUANCE_CONTROL`, and `RETIREMENT_CONTROL`
  wallets;
- the administrator's member wallet;
- an audited `MEMBER_CREATED` event.

Add an independent auditor if needed:

```bash
export DCMS_ADMIN_PASSWORD='a-long-unique-bootstrap-password'
/opt/dcms/current/bin/dcms-server --create-member auditor "Independent Auditor" AUDITOR,MEMBER
unset DCMS_ADMIN_PASSWORD
```

The interactive `pnpm run db:tui` is a development tool. A release-only server
does not include Node.js or the repository, so use the CLI commands above.
Create normal members later through **Administration -> Members** or the CLI;
each member receives the opening position exactly once.

For the Docker Compose stack in
[Configuration](CONFIGURATION.md#docker-compose), the app runs with
`DCMS_ENV=production` and migrations applied by the entrypoint. Bootstrap the
first administrator and council seats inside the app container; the password
must be at least 12 characters:

```bash
read -rsp 'Bootstrap password: ' DCMS_ADMIN_PASSWORD; echo
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --add-admin admin "Club Administrator"
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --bootstrap-member evaluator2 "Evaluator Two" DMC_MEMBER,EVALUATOR
unset DCMS_ADMIN_PASSWORD
```

Use `docker compose -f docker-compose.sqlite.yml exec ...` with the SQLite
compose file. Do not use `--seed-dev`; it is refused in production.

## 9. Install the systemd service

Create `/etc/systemd/system/dcms.service`:

```ini
[Unit]
Description=DevCoin Monetary System
After=network-online.target postgresql.service
Wants=network-online.target postgresql.service

[Service]
Type=simple
User=dcms
Group=dcms
WorkingDirectory=/var/lib/dcms
EnvironmentFile=/etc/dcms/env
ExecStart=/opt/dcms/current/bin/dcms-server
Restart=on-failure
RestartSec=3s
TimeoutStopSec=30s
KillSignal=SIGTERM
UMask=0027
LimitNOFILE=65536
StateDirectory=dcms
StateDirectoryMode=0750
ReadWritePaths=/var/lib/dcms
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=strict
ProtectHome=true
ProtectKernelTunables=true
ProtectKernelModules=true
ProtectControlGroups=true
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX AF_NETLINK
RestrictNamespaces=true
LockPersonality=true
RestrictSUIDSGID=true
RemoveIPC=true

[Install]
WantedBy=multi-user.target
```

`ProtectSystem=strict` makes the filesystem read-only except `/dev`, `/proc`,
`/sys`, and the paths listed in `ReadWritePaths`. The application writes only
under `/var/lib/dcms`; `StateDirectory=dcms` creates that directory with the
right owner. If you set `DCMS_AUDIT_ANCHOR_FILE` or another writable path outside
`/var/lib/dcms`, add it to `ReadWritePaths`.

Load and start the service:

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now dcms
sudo systemctl status dcms --no-pager
sudo journalctl -u dcms -n 100 --no-pager
```

If the service starts, check the health endpoint before exposing it:

```bash
curl -fsS http://127.0.0.1:8080/api/v1/health
```

Expected response: `{"status":"ok"}`. A `503` means the database probe failed;
read the journal and test `psql` with the runtime URL.

## 10. Put TLS in front of the service

The application listens on loopback and sends its own CSP, frame, nosniff,
referrer, permissions, and (with secure cookies) HSTS headers. Terminate TLS at
the proxy and do not weaken those headers.

### nginx

```nginx
server {
    listen 80;
    server_name dcms.example.edu;
    return 301 https://$host$request_uri;
}

server {
    listen 443 ssl http2;
    server_name dcms.example.edu;

    ssl_certificate     /etc/letsencrypt/live/dcms.example.edu/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/dcms.example.edu/privkey.pem;
    ssl_protocols       TLSv1.2 TLSv1.3;

    client_max_body_size 2m;
    proxy_read_timeout   120s;
    proxy_send_timeout   120s;

    location / {
        proxy_pass http://127.0.0.1:8080;
        proxy_http_version 1.1;
        proxy_set_header Host $host;
        proxy_set_header X-Forwarded-For $remote_addr;
        proxy_set_header X-Forwarded-Proto $scheme;
        proxy_set_header Upgrade $http_upgrade;
        proxy_set_header Connection "upgrade";
    }
}
```

`proxy_set_header X-Forwarded-For $remote_addr` overwrites the header, which
matches `DCMS_TRUST_PROXY=true`. If you use `$proxy_add_x_forwarded_for` and
want to preserve a chain, set `DCMS_TRUST_PROXY=false` and apply rate limits at
the proxy; otherwise clients can choose their apparent IP.

### Caddy

```text
dcms.example.edu {
    encode zstd gzip
    reverse_proxy 127.0.0.1:8080 {
        header_up X-Forwarded-For {remote_host}
        header_up X-Forwarded-Proto {scheme}
    }
}
```

Caddy obtains and renews certificates automatically. Set
`DCMS_TRUST_PROXY=true` when Caddy is the only ingress and overwrites the
forwarded address header.

**Behind Cloudflare:** both proxy configurations above must see the real client
address before setting `X-Forwarded-For`. With nginx, configure
`ngx_http_realip_module` with Cloudflare's published IP ranges and
`real_ip_header CF-Connecting-IP;` before using `$remote_addr`. With Caddy,
configure Cloudflare's ranges as `trusted_proxies` and use `{client_ip}`. Without
this, every request appears to come from a Cloudflare edge address, so login
rate limits and audit log addresses aggregate unrelated users.

After enabling the proxy, verify:

```bash
curl -fsS https://dcms.example.edu/api/v1/health
curl -sSI https://dcms.example.edu/ \
  | grep -Ei 'strict-transport-security|content-security-policy|x-content-type-options|x-frame-options|referrer-policy|permissions-policy'
curl -sSI https://dcms.example.edu/assets/app.js
```

Sign in through HTTPS and confirm the session cookie has `Secure`, `HttpOnly`,
and the expected `SameSite` setting. Do not advertise or expose port 8080.

## 11. Verification checklist

Run this after the first start and after every upgrade:

- [ ] `sha256sum -c dcms-linux-x86_64.tar.gz.sha256` passed on the downloaded
  archive.
- [ ] `verify-runtime.sh` reports no missing libraries (or
  `verify-runtime.cmd` succeeds on Windows).
- [ ] `BUILD-INFO.txt` matches the intended tag and commit.
- [ ] `RUNTIME-DEPENDENCIES.txt` packages are installed (or bundled on Windows).
- [ ] `systemctl status dcms` is active, with no restart loop (or the Windows
  service is running).
- [ ] `curl -fsS http://127.0.0.1:8080/api/v1/health` returns `ok`.
- [ ] `curl -fsS https://dcms.example.edu/api/v1/health` returns `ok`.
- [ ] The proxy redirects HTTP to HTTPS and serves a valid certificate.
- [ ] Security headers and secure cookies are present.
- [ ] The login page loads and `/assets/app.js` returns JavaScript.
- [ ] The first administrator signs in, changes the bootstrap password, and
  enrolls MFA.
- [ ] At least two council seats exist with `DMC_MEMBER,EVALUATOR`.
- [ ] An ordinary member can see their wallet.
- [ ] `GET /api/v1/audit/verify` returns `"valid": true` for an authorized
  administrator, auditor, or DMC session.
- [ ] A database backup completes and a scratch restore succeeds.
- [ ] The reverse proxy access log shows no unexpected public access to 8080 or
  PostgreSQL.
- [ ] The deployment log records the tag, commit, checksum, operator, and time.

## 12. Upgrades and rollback

Use a new versioned directory for every release. Do not overwrite the active
tree.

### 12.1 Upgrade

SQLite upgrades use the same versioned-directory flow. Point
`DCMS_MIGRATIONS_DIR` at `share/dcms/migrations-sqlite` instead of the
PostgreSQL directory; there is no grants step for SQLite.

1. Read the release notes and `BUILD-INFO.txt`; confirm the target is still
   Ubuntu 24.04 or newer.
2. Download and verify the new archive as in section 5.
3. Take a database backup, evidence backup, and a copy of `/etc/dcms`.
4. Install the new tree under `/opt/dcms/releases/<new-version>` and run
   `verify-runtime.sh` and `--help`.
5. Install any new runtime packages from the new manifest.
6. Stop the service:
   `sudo systemctl stop dcms`.
7. Run the new release's migrations with the owner role, then rerun
   `/etc/dcms/grants.sql`:
   ```bash
   sudo -u dcms bash -c "
     set -a
     . /etc/dcms/migrate.env
     set +a
     DCMS_MIGRATIONS_DIR=/opt/dcms/releases/<new-version>/share/dcms/migrations-postgres \
       /opt/dcms/releases/<new-version>/bin/dcms-server --migrate
   "
   sudo -u postgres psql -d dcms -f /etc/dcms/grants.sql
   ```
   With SQLite, load `/etc/dcms/env` instead and skip the grants command and
   `psql` steps.
8. Switch the symlink atomically:
   ```bash
   sudo ln -sfn /opt/dcms/releases/<new-version> /opt/dcms/current
   readlink -f /opt/dcms/current
   ```
9. Start the service and repeat the verification checklist:
   `sudo systemctl start dcms`.
10. Keep the previous release directory and backup until the rollback window
    closes.

### 12.2 Rollback

Application-only rollback, when no migration changed the schema:

```bash
sudo systemctl stop dcms
sudo ln -sfn /opt/dcms/releases/<previous-version> /opt/dcms/current
sudo systemctl start dcms
curl -fsS http://127.0.0.1:8080/api/v1/health
```

If a migration changed the schema incompatibly, restoring the previous binary
may not be enough. Restore the pre-upgrade database backup, install the matching
release, restore the evidence and configuration, and start again. Migrations are
forward-only; there is no down-migration command. Test the restore procedure
before relying on it.

## 13. Backups and restore

### 13.1 Database

Dump with the backup role:

```bash
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/backup.env
  set +a
  pg_dump --format=custom --no-owner --no-privileges --no-password \
    --file "/var/backups/dcms/dcms-$(date -u +%Y%m%dT%H%M%SZ).dump" \
    "$DCMS_DATABASE_URL"
'
```

Encrypt the dump with the organization's approved tool and copy it to an
off-host location. Do not leave unencrypted dumps on the application host. Keep
enough generations to cover the restore window and test a restore at least
quarterly.

A scratch restore:

```bash
sudo -u postgres createdb -O dcms_owner dcms_restore
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/migrate.env
  set +a
  RESTORE_URL="${DCMS_DATABASE_URL%/*}/dcms_restore"
  pg_restore --dbname="$RESTORE_URL" --no-owner \
    /var/backups/dcms/dcms-YYYYMMDDTHHMMSSZ.dump
'
sudo -u postgres psql -d dcms_restore -c 'SELECT count(*) FROM ledger_transactions;'
```

Do not run `pg_restore --clean` against the live database. For a real recovery,
follow your incident procedure: stop the service, preserve the failed database
if possible, recreate the target database, restore as the owner role, rerun
`/etc/dcms/grants.sql`, restore the evidence and environment files, run the
release migrations if the dump predates the installed release, start the
service, and run the verification checklist.

With SQLite there is no role or grants step. Back up online with:

```bash
sudo -u dcms sqlite3 /var/lib/dcms/dcms.db \
  "VACUUM INTO '/var/backups/dcms/dcms-$(date -u +%Y%m%dT%H%M%SZ).db'"
```

`VACUUM INTO` produces a consistent single-file copy while the server is
running; copy it off-host encrypted. To verify a copy, open it with
`sqlite3 <backup> "PRAGMA integrity_check; PRAGMA foreign_key_check;"`, start a
scratch `dcms-server` against the copy on a spare port, and check
`/api/v1/health` and the audit verification endpoint. To restore, stop the
service, move the current database, `-wal`, and `-shm` files aside, copy the
verified backup into place as the `dcms` user, start the service, and run the
verification checklist. The repository also includes `scripts/restore-drill.py`
for an automated SQLite restore drill.

### 13.2 Evidence, configuration, and keys

Back up:

- the database;
- `/var/lib/dcms/runtime-data` (the evidence objects, quarantine, and any
  in-progress uploads you choose to keep);
- `/etc/dcms/env`, `/etc/dcms/migrate.env`, `/etc/dcms/backup.env`, and
  `/etc/dcms/grants.sql`;
- the release's `BUILD-INFO.txt` and `RUNTIME-DEPENDENCIES.txt`.

A simple evidence copy:

```bash
sudo tar -C /var/lib/dcms -czf /var/backups/dcms/evidence-$(date -u +%Y%m%d).tar.gz \
  --exclude=runtime-data/temporary-uploads \
  runtime-data
```

`temporary-uploads` holds incomplete chunks. Excluding it loses in-progress
uploads, not accepted evidence. Encrypt and copy the archive off-host. The
evidence store is content-addressed and append-only in normal operation, but it
still needs a tested restore path.

If `DCMS_MFA_KEY` is lost, existing MFA secrets cannot be decrypted. If
`DCMS_AUDIT_SIGNING_KEY` is lost, new snapshots can still be signed with a new
key, but old signatures must be verified with the old key. Keep the environment
files with the same protection as the database.

## 14. Monitoring and maintenance

- Health: poll `GET /api/v1/health` from the proxy or a private monitor. Alert
  on non-200 and on repeated `systemctl` restarts.
- Logs: `journalctl -u dcms --since "1 hour ago"`; proxy access and error logs;
  PostgreSQL logs when PostgreSQL is used. The application does not log
  passwords or tokens.
- Disk: monitor `/var/lib/dcms` and database growth (PostgreSQL data or the
  SQLite file and its `-wal` sidecar). The evidence retention worker runs
  hourly; confirm expired uploads and retention holds behave as intended.
- Database: monitor connections, long transactions, locks, and backup success.
  The default pool is 8 connections.
- TLS: monitor certificate expiry and proxy renewal.
- Backups: record each dump, its checksum, and its off-host copy. A backup that
  has never been restored is not a recovery plan.
- Updates: apply Ubuntu and PostgreSQL security updates during a maintenance
  window, then restart and verify. Upgrade DCMS only through a tagged release.
  SQLite deployments still need operating-system updates; the server binary
  bundles its SQLite library.
- Rate limits: the application has an in-process global API limit and login
  throttles. A restart resets them. Keep proxy limits as well.
- Multiple processes: run one `dcms-server` per database unless you have
  reviewed the schedulers, outbox worker, and in-process rate limiter. The
  supported topology is a single process against a single PostgreSQL primary,
  or one process against a local SQLite file.

### Evidence scanning

If `DCMS_EVIDENCE_SCANNER` is configured, the scheduler scans a small batch each
minute and leaves unscanned files quarantined. The command must accept a file
path and exit non-zero on detection. Run a bounded manual pass with:

```bash
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/env
  set +a
  /opt/dcms/current/bin/dcms-server --scan-evidence /usr/local/bin/dcms-scan
'
```

If no scanner is configured, files remain `NOT_SCANNED` and quarantined. This is
safe, but it is not a substitute for a scanner. See
[Evidence](EVIDENCE.md).

### Load and capacity

The recorded single-host load baseline is in
[operations/DEPLOYMENT_READINESS.md](operations/DEPLOYMENT_READINESS.md). It is
a development measurement, not a production capacity guarantee. The server uses
one thread per request while a database call is in flight; keep transactions
short, size the database pool to the host, and load-test with your proxy and
database before a large event.

## 15. Troubleshooting

| Symptom | Check | Fix |
|---|---|---|
| `GLIBC_2.39 not found` or `GLIBC_2.38 not found` | `getconf GNU_LIBC_VERSION` | Use Ubuntu 24.04 or newer. Rebuild for the target rather than copying the binary to an older host. |
| `error while loading shared libraries` | `./verify-runtime.sh`; `ldd bin/dcms-server` | Install the packages listed in `RUNTIME-DEPENDENCIES.txt` on the server. |
| `DCMS_COOKIE_SECURE must be true in production` | `/etc/dcms/env` | Set `DCMS_COOKIE_SECURE=true` and restart. |
| `DCMS_MFA_KEY must be 64 hexadecimal characters` | Key length | Generate a 32-byte key with `openssl rand -hex 32`; do not quote it. |
| `password authentication failed for user "dcms_runtime"` | `psql "$DCMS_DATABASE_URL"`; `pg_hba.conf` | Correct the role password, database name, or authentication method. |
| `permission denied for table ...` | Runtime grants | Run `/etc/dcms/grants.sql` as the owner/superuser; confirm the runtime role is not the owner. |
| Migration fails | PostgreSQL log; `schema_migrations` | Stop, restore the pre-upgrade backup, fix the cause, and retry. Do not edit applied migrations. |
| `502 Bad Gateway` | `systemctl status dcms`; `ss -ltnp` | The app is not listening on loopback port 8080, or the proxy points at the wrong port. |
| `413 Request Entity Too Large` | Proxy `client_max_body_size`; evidence chunk size | Allow at least 1 MB and keep chunks at or below the application limit. |
| WebSocket fails or disconnects | Proxy `Upgrade`/`Connection` headers | Forward the upgrade headers; test the real-time page through the proxy. |
| Login works but API calls return 403 CSRF | Cookie domain, HTTPS, proxy host | Use one origin, verify secure cookies, clear stale cookies, and keep the proxy host header stable. |
| TOTP codes fail after a restore | `DCMS_MFA_KEY` | Restore the original key. A different key cannot decrypt existing enrollments. |
| `permission denied` on evidence files | Ownership of `/var/lib/dcms` | Set `dcms:dcms` and mode `0750`; check AppArmor or other MAC logs. |
| Service exits immediately | Journal and environment file | Missing library, invalid key, database failure, or a path blocked by systemd hardening. |
| Port already in use | `ss -ltnp` shows 8080 held by another process | Stop the conflicting process or change `DCMS_LISTEN_PORT` and the proxy upstream. |
| 429 during sign-in | Throttle | Wait for the window; confirm the proxy overwrites the client IP; do not disable throttling. |
| Disk full | `df -h`; evidence and PostgreSQL logs | Free space, verify retention, move backups off-host, and alert before the volume fills. |
| Audit verification fails | Key, anchor, and database history | Restore the correct key and backup; investigate any out-of-band database edits. |

## 16. Security and deployment gates

The release artifact and this runbook do not make a deployment certified or
approved. Before using real student data, real money, or physical assets:

1. Complete an independent security review and a privacy review.
2. Obtain jurisdiction-specific legal, tax, and education review.
3. Verify TLS, headers, cookies, redirects, upload limits, and the proxy
   configuration on the actual host.
4. Perform a manual assistive-technology review; automated axe checks are not a
   substitute.
5. Decide and record the accepted limitations in
   [KNOWN_LIMITATIONS.md](development/KNOWN_LIMITATIONS.md).
6. Confirm backup, restore, incident response, and contact-tree ownership.
7. Verify the release checksum and record the tag and commit. The release is not
   cryptographically signed; protect the GitHub account and review release
   assets before trusting them.

No automated workflow connects to the production server. The release ends at
the GitHub Release; installation and operation are the operator's responsibility.

## 17. Quick reference

```text
Release page       https://github.com/biszdevelopers/dev-coins/releases
Build and release  https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md
Active release     /opt/dcms/current
Versioned releases /opt/dcms/releases/<version>
Service            systemctl status dcms
Logs               journalctl -u dcms -f
Health             curl -fsS http://127.0.0.1:8080/api/v1/health
Runtime env        /etc/dcms/env
Migration env      /etc/dcms/migrate.env
Backup env         /etc/dcms/backup.env
Grants             /etc/dcms/grants.sql
Evidence           /var/lib/dcms/runtime-data
Migrations         /opt/dcms/current/share/dcms/migrations-<engine>
Migrate            dcms-server --migrate
Bootstrap admin    dcms-server --add-admin <username> "<display name>"
```
