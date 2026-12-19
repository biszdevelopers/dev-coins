# Building and releasing DCMS on GitHub Actions

DCMS is compiled, tested, and packaged by GitHub Actions into native releases
for Linux and Windows. You do not need a C++ toolchain, CMake, Ninja, Drogon,
PostgreSQL development headers, or Node.js on the server that runs a release.
The workflows never connect to a production server and never run a deployment
step. Both release artifacts contain the same server with PostgreSQL 18 and
SQLite 3 support.

## Target environments

| Item | Linux release | Windows release |
|---|---|---|
| Build host | Ubuntu 24.04, x86-64 | Windows Server 2022 runner, MSYS2 UCRT64, x86-64 |
| Compiler | GCC 13, C++17 | MinGW-w64 GCC (UCRT64), C++17 |
| Artifact | `dcms-linux-x86_64.tar.gz` | `dcms-windows-x86_64.zip` |
| Runtime requirement | Ubuntu 24.04 or newer with glibc 2.39+, packages in `RUNTIME-DEPENDENCIES.txt` | Windows 10 or 11 x86-64; all non-system DLLs are bundled in `bin/` |
| Database backends | PostgreSQL 18 (libpq) and SQLite 3 (embedded) | PostgreSQL 18 (bundled libpq) and SQLite 3 (embedded) |
| Checksum | `dcms-linux-x86_64.tar.gz.sha256` | `dcms-windows-x86_64.zip.sha256` |

Drogon v1.9.9 and GoogleTest v1.14.0 are fetched by CMake `FetchContent` at the
versions pinned in `CMakeLists.txt`. Drogon is built with PostgreSQL and SQLite
support; MySQL and Redis stay disabled. The Linux runtime needs `libpq5` and
`libsqlite3-0` (listed with the exact package command in the archive's
runtime manifest). The Windows archive bundles its DLLs and needs no MSYS2,
MinGW, Visual C++ redistributable, or compiler on the target machine.

No Docker, Docker Compose, Kubernetes, SSH, or production credentials are used
in the release workflows.

## Two paths

- **Source checkout:** clone the repository, install the development toolchain,
  and run the application locally. Use this for development, review, tests, and
  demos. The complete clone, source-archive, build, test, and run instructions
  are in [docs/development/SOURCE_CHECKOUT.md](docs/development/SOURCE_CHECKOUT.md).
- **Published release:** download the native Linux or Windows artifact built by
  this workflow, verify its checksum, and install it on a server. The full server
  runbook for both operating systems and both databases is
  [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

## Workflows

### Continuous integration: `.github/workflows/ci.yml`

CI runs on:

- every push to `main`;
- every pull request;
- manual dispatch from the Actions tab.

The Linux job installs the native build, PostgreSQL, and SQLite dependencies,
restores a ccache compiler cache, configures CMake with Ninja in Release mode,
builds every target, and runs the complete CTest suite. It then runs the
black-box smoke suite against a temporary PostgreSQL 18 database and the smoke
and feature suites against a temporary SQLite database. The Windows job builds
and tests with MSYS2 UCRT64. The frontend, documentation, and security
workflows are independent.

To trigger a manual CI run:

1. Open **Actions** in the GitHub repository.
2. Select **CI**.
3. Select **Run workflow** on the `main` branch.

Or use the GitHub CLI:

```bash
gh workflow run ci.yml --ref main
```

### Release: `.github/workflows/release.yml`

The release workflow runs when a tag beginning with `v` is pushed, for example
`v0.4.0`. It builds both native artifacts in parallel:

- **Linux** (`ubuntu-24.04`): builds the ES5 frontend, compiles a Release build,
  runs CTest, runs the PostgreSQL 18 and SQLite integration suites, scans for
  secrets, packages `dcms-linux-x86_64.tar.gz`, and verifies its checksum and
  `verify-runtime.sh`.
- **Windows** (`windows-2022`, MSYS2 UCRT64): builds the ES5 frontend, compiles a
  Release build, runs CTest, scans for secrets, packages
  `dcms-windows-x86_64.zip` with all required DLLs, and verifies its checksum
  and `verify-runtime.cmd`.

The publish job downloads both artifacts, assembles combined release notes and
`SHA256SUMS`, verifies every checksum, and creates or updates the GitHub Release
with:

- `dcms-linux-x86_64.tar.gz` and `dcms-linux-x86_64.tar.gz.sha256`
- `dcms-windows-x86_64.zip` and `dcms-windows-x86_64.zip.sha256`
- `SHA256SUMS`

The workflow ends at the GitHub Release. It does not install the service, run
migrations on a server, or connect to production. The detailed server runbook,
including PostgreSQL and SQLite setup, Windows zip deployment, Linux systemd,
TLS, upgrades, rollback, backups, and verification, is
[docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

The release workflow can also be started manually from the Actions tab. A manual
run builds and packages both artifacts but does not publish a release; only a
`v*` tag publishes.

## Dependencies

The Linux jobs install these Ubuntu packages before configuring CMake:

- `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `git`, `ccache`, `curl`, `ca-certificates`;
- `libpq-dev`, `libsqlite3-dev`, `libsodium-dev`, `libssl-dev`, `libjsoncpp-dev`;
- `uuid-dev`, `zlib1g-dev`, `libbrotli-dev`, `libc-ares-dev`;
- `postgresql-18`, `postgresql-client-18`, `python3`.

PostgreSQL 18 comes from the official `apt.postgresql.org` repository because
Ubuntu 24.04 ships an older major version and the application is tested against
18. The test cluster is created under `$RUNNER_TEMP` on port 55432 and is
destroyed with the job. It never uses an external database or production
credentials.

The Windows jobs install the MSYS2 UCRT64 toolchain and libraries:

- `git`, `gcc`, `cmake`, `ninja`, `postgresql`, `sqlite3`, `libsodium`, `openssl`,
  `jsoncpp`, `zlib`, `brotli`, `c-ares`, and `7zip`.

CMake downloads Drogon and GoogleTest from their pinned Git tags. The Linux
build uses ccache with a key that includes the operating system, compiler, C++
standard, build configuration, dependency versions, and the current CMake
files. A cache hit only reuses compiler output whose inputs and compiler command
line match; stale objects cannot silently enter a release.

## Creating a release

Commit the version you want to release, then create and push an annotated tag:

```bash
git tag -a v0.4.0 -m "DCMS v0.4.0"
git push origin v0.4.0
```

The tag push starts `.github/workflows/release.yml` from that exact tagged
commit. When both platform builds and tests pass, the workflow publishes a
GitHub Release at:

```text
https://github.com/biszdevelopers/dev-coins/releases
```

The archives contain:

```text
dcms-linux-x86_64/
  bin/dcms-server
  share/dcms/frontend/
  share/dcms/migrations-postgres/
  share/dcms/migrations-sqlite/
  share/dcms/content/
  BUILD-INFO.txt
  RUNTIME-DEPENDENCIES.txt
  verify-runtime.sh

dcms-windows-x86_64/
  bin/dcms-server.exe
  bin/*.dll
  share/dcms/frontend/
  share/dcms/migrations-postgres/
  share/dcms/migrations-sqlite/
  share/dcms/content/
  BUILD-INFO.txt
  RUNTIME-DEPENDENCIES.txt
  verify-runtime.cmd
```

`BUILD-INFO.txt` records the release version, Git commit, build host,
architecture, compiler, C++ standard, build configuration, Drogon version,
database backends, and the workflow run. `RUNTIME-DEPENDENCIES.txt` records every
shared library and Ubuntu package on Linux, or every bundled DLL on Windows,
together with the install layout and required environment variables for both
database engines.

## Download and verify from a shell

### Linux

```bash
VERSION=v0.4.0
mkdir -p "/tmp/dcms-$VERSION" && cd "/tmp/dcms-$VERSION"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
tar -xzf dcms-linux-x86_64.tar.gz
cd dcms-linux-x86_64
cat BUILD-INFO.txt
cat RUNTIME-DEPENDENCIES.txt
./verify-runtime.sh
```

`wget` works in place of `curl` (`wget -q -O <file> <url>`), and `gh` avoids
manual URLs:

```bash
gh release download v0.4.0 --repo biszdevelopers/dev-coins \
  --pattern 'dcms-linux-x86_64.tar.gz*' --dir "/tmp/dcms-v0.4.0"
```

The release page also has `SHA256SUMS` covering both platforms:

```bash
curl -fLO "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/SHA256SUMS"
sha256sum -c SHA256SUMS
```

To build from source instead, clone the repository or download a source archive
from a shell; commands for HTTPS/SSH clones, source zip/tar archives, and tag
checkouts are in [docs/development/SOURCE_CHECKOUT.md](docs/development/SOURCE_CHECKOUT.md).

### Windows (PowerShell)

```powershell
$Version = "v0.4.0"
$Dir = Join-Path $env:TEMP "dcms-$Version"
New-Item -ItemType Directory -Force $Dir | Out-Null
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip" -OutFile "$Dir\dcms-windows-x86_64.zip"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip.sha256" -OutFile "$Dir\dcms-windows-x86_64.zip.sha256"
Get-FileHash "$Dir\dcms-windows-x86_64.zip" -Algorithm SHA256
Expand-Archive -LiteralPath "$Dir\dcms-windows-x86_64.zip" -DestinationPath C:\
C:\dcms-windows-x86_64\verify-runtime.cmd
type C:\dcms-windows-x86_64\BUILD-INFO.txt
type C:\dcms-windows-x86_64\RUNTIME-DEPENDENCIES.txt
```

`curl.exe -fL -o <file> <url>` works from `cmd.exe` or PowerShell, and in Git
Bash or MSYS2 `sha256sum -c dcms-windows-x86_64.zip.sha256` verifies the same
checksum. Compare the `Get-FileHash` output with the value in the `.sha256`
file, or check it against `SHA256SUMS`.

The checksum proves that the archive matches the checksum file. It is not a
digital signature. Download from the expected GitHub repository and review the
release tag and commit before trusting the pair.

## Install on the production server

The workflows never copy files or run remote commands. Installation is manual.
The authoritative runbook for both operating systems and both databases is
[docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

### Linux

A typical versioned layout is `/opt/dcms`:

```bash
VERSION=v0.4.0
RELEASE_DIR="/opt/dcms/releases/$VERSION"
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases "$RELEASE_DIR"
sudo tar -xzf dcms-linux-x86_64.tar.gz --strip-components=1 -C "$RELEASE_DIR"
sudo ln -sfn "$RELEASE_DIR" /opt/dcms/current
```

Set the runtime environment before starting the server. Common values:

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_MFA_KEY=<64 hexadecimal characters>
DCMS_STATIC_DIR=/opt/dcms/current/share/dcms/frontend
DCMS_CONTENT_DIR=/opt/dcms/current/share/dcms/content
DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
```

Then choose the database. PostgreSQL uses a separate owner role for migrations:

```dotenv
DCMS_DATABASE_URL=postgresql://dcms_runtime:secret@127.0.0.1:5432/dcms
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-postgres
```

SQLite needs only a writable local file and no database service:

```dotenv
DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-sqlite
```

Create `/var/lib/dcms/runtime-data` with write access for the service account.
Apply migrations with the selected engine's migration directory:

```bash
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/migrate.env
  set +a
  /opt/dcms/current/bin/dcms-server --migrate
'
```

The full runbook covers the separate PostgreSQL owner, runtime, and backup roles,
SQLite backup and restore, `/etc/dcms/env`, `/etc/dcms/migrate.env`, and
`/etc/dcms/backup.env`, the systemd unit, the nginx/Caddy TLS configuration, the
verification checklist, and the upgrade/rollback procedure.

### Windows

Extract the zip, run `verify-runtime.cmd`, and provide the same environment
variables through the service configuration. For SQLite:

```powershell
$root = "C:\dcms-windows-x86_64"
$env:DCMS_DATABASE_PATH = "$root\data\dcms.db"
$env:DCMS_MIGRATIONS_DIR = "$root\share\dcms\migrations-sqlite"
$env:DCMS_STATIC_DIR = "$root\share\dcms\frontend"
$env:DCMS_CONTENT_DIR = "$root\share\dcms\content"
$env:DCMS_MFA_KEY = "<64 hexadecimal characters>"
.\bin\dcms-server.exe --migrate
.\bin\dcms-server.exe
```

For PostgreSQL, set `DCMS_DATABASE_URL` and point `DCMS_MIGRATIONS_DIR` at
`$root\share\dcms\migrations-postgres`. See
[docs/DEPLOYMENT.md](docs/DEPLOYMENT.md#windows-deployment-zip) for service
registration, backups, and TLS guidance.

## Verification boundary

The workflows verify compilation, CTest, migrations, seed data, server startup,
the API smoke/feature suites, frontend asset generation, package contents,
dynamic library resolution, the archive checksum, and the Windows and Linux
launcher checks. They do not verify the production host, network, TLS proxy,
backup policy, or a live deployment. Those remain manual operational steps.
