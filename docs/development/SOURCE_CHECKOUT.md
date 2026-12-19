# Source checkout

This page covers the source-code path: clone the public GitHub repository or
download a source archive from a shell, build DCMS locally, run the tests, and
start the development server. The source checkout is for development, review,
and auditing. The supported production installation is a published release: the
Linux `tar.gz` or Windows `zip` described in
[Server deployment](../DEPLOYMENT.md); do not build a compiler toolchain on the
production host.

## 1. Clone or download the source from a shell

HTTPS clone, public read access, no GitHub account required:

```bash
git clone https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
```

SSH clone, when your GitHub account has an SSH key:

```bash
git clone git@github.com:biszdevelopers/dev-coins.git
cd dev-coins
```

GitHub CLI alternative:

```bash
gh repo clone biszdevelopers/dev-coins
cd dev-coins
```

You can also download a source archive without Git and extract it from a shell:

```bash
# Latest main branch source tarball
curl -fL -o dcms-main.tar.gz \
  https://github.com/biszdevelopers/dev-coins/archive/refs/heads/main.tar.gz
tar -xzf dcms-main.tar.gz
cd dev-coins-main

# Latest main branch source zip (Linux/macOS unzip, or Windows Expand-Archive)
curl -fL -o dcms-main.zip \
  https://github.com/biszdevelopers/dev-coins/archive/refs/heads/main.zip
unzip dcms-main.zip
cd dev-coins-main
```

```powershell
# Windows PowerShell equivalents
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/archive/refs/heads/main.zip" -OutFile dcms-main.zip
Expand-Archive -LiteralPath .\dcms-main.zip -DestinationPath .
cd .\dev-coins-main
```

`wget` works in place of `curl`. A source archive has no `.git` directory, so
version commands such as `git describe` are unavailable; the tagged source
archives are at
`https://github.com/biszdevelopers/dev-coins/archive/refs/tags/<tag>.tar.gz`
and `.zip`.

The repository has no Git submodules and no Git LFS requirement. CMake fetches
Drogon v1.9.9 and GoogleTest v1.14.0 at configure time using the versions pinned
in `CMakeLists.txt`.

Verify the checkout:

```bash
git status
git log -1 --oneline
git describe --tags --always
git remote -v
```

The default branch is `main`. To build the exact source of a published release,
clone or check out its tag:

```bash
git clone --branch v0.4.0 --depth 1 \
  https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
git describe --tags --exact-match
```

Or, in an existing clone:

```bash
git fetch --tags
git checkout v0.4.0
```

`main` contains the latest documentation and development changes. A release tag
contains the source that produced the published artifact; its documentation may
be older than the current `main`. Do not mix a release binary with a different
checkout's database migrations.

## 2. Prerequisites

The complete toolchain table and platform notes are in
[Development](DEVELOPMENT.md). At minimum:

- Git, a C++17 compiler, CMake 3.24 or newer, and Ninja.
- SQLite development headers (`libsqlite3-dev` or the MSYS2 equivalent) for the
  embedded SQLite backend, and PostgreSQL 18 client and server binaries
  (`initdb`, `pg_ctl`, `psql`) for the PostgreSQL path. The SQLite path needs
  no database service.
- Node.js 20 or newer and pnpm 10 or newer for the ES5 frontend and docs.
- GNU Make 4 or newer for the short commands; every step has a CMake equivalent.
- On Windows, use the MSYS2 UCRT64 shell and install the packages listed in
  [Development](DEVELOPMENT.md).

`make doctor` reports the detected compiler, CMake, Ninja, PostgreSQL, Node,
pnpm, database, and configuration state. It is a readiness report, not a test
result.

## 3. One-command development setup

From the repository root:

```bash
make dev
```

This creates `.env` with generated secrets, initializes a project-local
PostgreSQL cluster, applies migrations, loads development seed data, builds the
server and frontend, and starts the server on `http://127.0.0.1:8080/`.

The seed accounts are printed by `make seed`:

| Username | Password | Roles |
|---|---|---|
| `admin` | `ChangeMe!Admin1` | ADMIN, DMC_MEMBER, MARKET_ADMIN, BOUNTY_REVIEWER |
| `evaluator1` | `ChangeMe!Eval1` | DMC_MEMBER, EVALUATOR, BOUNTY_REVIEWER, AUDITOR |
| `evaluator2` | `ChangeMe!Eval2` | DMC_MEMBER, EVALUATOR, AUDITOR |
| `alice` | `ChangeMe!Alice1` | MEMBER |
| `bob` | `ChangeMe!Bob1` | MEMBER |

Change these passwords before any shared use. The seed is development data and
is refused when `DCMS_ENV=production`.

## 4. Manual setup and build

The individual steps are:

```bash
make setup       # create .env, generate the database password and MFA key
make doctor      # inspect toolchain, database, and configuration readiness
make db-init     # create and start the project-local PostgreSQL cluster
make migrate     # apply the selected engine's migrations (PostgreSQL by default)
make seed        # create the development organization and demo accounts
make             # build the C++ binaries and the ES5 frontend
make test        # run CTest
make run         # start the server
```

To use an existing PostgreSQL service instead of the project-local cluster,
skip `make db-init`, set `DCMS_DATABASE_URL` in `.env`, and run `make migrate`.
The URL must point at PostgreSQL 18 or newer; see
[Configuration](../CONFIGURATION.md).

Raw CMake equivalent:

```bash
cmake --preset dev
cmake --build --preset dev --parallel
ctest --preset dev --output-on-failure
```

Build outputs:

```text
build/dev/dcms-server       HTTP server
build/dev/dcms-sim          economic simulator
build/dev/dcms-tests        GoogleTest suite
build/dev/dcms-domain-tests domain-only GoogleTest suite
frontend/public/assets/     generated ES5 bundle
frontend/public/css/        generated stylesheet
```

## 5. Run and inspect

```bash
make run
```

Open <http://127.0.0.1:8080/>. Override the listener when needed:

```bash
DCMS_LISTEN_PORT=9090 make run
```

PowerShell:

```powershell
$env:DCMS_LISTEN_PORT = "9090"; make run
```

Health and documentation endpoints:

```bash
curl -fsS http://127.0.0.1:8080/api/v1/health
```

The health response is `{"status":"ok"}` when the database probe succeeds. The
frontend is served from `frontend/public`; `DCMS_STATIC_DIR` can point elsewhere.
`DCMS_LISTEN_ADDRESS` defaults to `127.0.0.1`.

## 6. Run the verification suites

With the development server running and a freshly seeded database:

```bash
make test          # CTest: unit, domain, security, fuzz
make smoke         # black-box API and security smoke suite
make extended      # extended API integration suite
make e2e           # Playwright browser suite
```

The smoke, extended, and browser suites mutate the development database. Reset
and reseed before repeating them:

```bash
make db-reset FORCE=1
make migrate seed
```

The black-box suites are destructive and are not idempotent. Run a destructive
suite against a fresh seed, or use a disposable database. If the test process
points at a database other than the one in `.env`, export the same
`DCMS_DATABASE_URL`, `DCMS_MFA_KEY`, `DCMS_EVIDENCE_ROOT`, `DCMS_CONTENT_DIR`,
and `DCMS_MIGRATIONS_DIR` that the server uses. Some suites invoke the server
CLI to create a second administrator, collect evidence garbage, or scan
evidence; those commands must reach the same database and evidence store.

Subsystem suites are available through the Makefile and `scripts/` directory;
see the task list in [Development](DEVELOPMENT.md) and the results in
[TEST_RESULTS.md](../../TEST_RESULTS.md). They also use the running server and
the seeded development database.

## 7. Update a checkout

```bash
git fetch origin
git pull --ff-only
pnpm install --frozen-lockfile
make migrate
make
make test
```

If the checkout is on a release tag, switch back to `main` first or create a new
worktree:

```bash
git switch main
git pull --ff-only
```

Do not force-push over local changes or edit an applied migration. Use a new
migration file.

## 8. Source checkout versus release artifact

| Path | Use it for | What you need | Where it ends |
|---|---|---|---|
| Source checkout or source archive | Development, review, tests, local demos | Compiler, CMake, Ninja, Node, pnpm, and PostgreSQL or SQLite | `make run` or a local install |
| GitHub Release (Linux `tar.gz` or Windows `zip`) | A production or pilot server | Linux host with runtime packages or Windows 10/11, and PostgreSQL 18 or SQLite | Manual server install and service setup |

The release artifacts are built by GitHub Actions from a tagged source commit.
They do not include compilers, Node.js, pnpm, or development headers. The
server runbook starts at [Server deployment](../DEPLOYMENT.md) and covers both
operating systems and both database engines. Build and release pipeline details
are in [BUILDING.md](../../BUILDING.md).

For a release binary (no compiler), download the archive from a shell:

```bash
VERSION=v0.4.0
mkdir -p "/tmp/dcms-$VERSION" && cd "/tmp/dcms-$VERSION"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/$VERSION/dcms-linux-x86_64.tar.gz.sha256"
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
tar -xzf dcms-linux-x86_64.tar.gz
```

```powershell
# Windows release zip
$Version = "v0.4.0"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/dcms-windows-x86_64.zip" -OutFile dcms-windows-x86_64.zip
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/$Version/SHA256SUMS" -OutFile SHA256SUMS
Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256
Expand-Archive -LiteralPath .\dcms-windows-x86_64.zip -DestinationPath C:\
```

`gh release download v0.4.0 --repo biszdevelopers/dev-coins --pattern 'SHA256SUMS'`
and the browser release page work too. Note that release asset archives are
different from the GitHub source archives: source archives contain the code and
build files, while release assets contain the compiled `dcms-server` (or
`dcms-server.exe`), frontend, migrations, content, and bundled runtime DLLs on
Windows.

## 9. Clone and build troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `Permission denied (publickey)` | SSH key is not configured on GitHub | Use the HTTPS clone URL, add your key to GitHub, or use `gh auth login`. |
| `git: command not found` | Git is not installed | Install Git; on Windows, use the MSYS2 UCRT64 shell or Git Bash. |
| `CMake cannot find Drogon` | No local Drogon and the fetch failed | Allow network access and Git, or install a compatible Drogon package; see [Development](DEVELOPMENT.md). |
| `CMake cannot find libsodium`, OpenSSL, or PostgreSQL | Missing development headers | Install the platform packages listed in [Development](DEVELOPMENT.md) and [Configuration](../CONFIGURATION.md). |
| `bash: $'\r': command not found` or scripts fail with CRLF | Windows line-ending conversion | Clone with `git clone -c core.autocrlf=false ...`, use WSL, or use the MSYS2 shell. |
| Windows path-length errors | Deep `build/_deps` paths | Enable `git config --global core.longpaths true` and use a short clone path. |
| `ERR_PNPM_LOCKFILE_MISMATCH` | `package.json` and `pnpm-lock.yaml` differ | Use the lockfile from the same checkout; run `pnpm install --frozen-lockfile`. |
| `DCMS_DATABASE_URL is not set` | `.env` missing or wrong directory | Run `make setup` from the repository root, or set the variable explicitly. |
| `DCMS_MFA_KEY must be 64 hexadecimal characters` | Placeholder or truncated key | Generate a 32-byte key with `openssl rand -hex 32`. |
| Connection refused on the database port | Project cluster not running | Run `make db-start`; inspect `make doctor`. |
| Port 8080 already in use | Another server is running | Stop it or set `DCMS_LISTEN_PORT` and use the new port. |
| CTest passes but the browser suite fails | Server not running or stale seed | Start the server on the expected base URL and reseed the development database. |

If the build still fails, collect `make doctor`, `git status`, `git log -1`, the
full CMake configure output, and the first failing compiler or linker error.
Do not paste secrets, `.env` values, or database URLs into an issue.
