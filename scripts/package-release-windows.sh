#!/usr/bin/env bash
# Package a native Windows release of dcms-server with runtime assets, bundled
# DLLs, dependency manifest, checksum, build metadata, and a launcher check.
# This script runs in MSYS2 UCRT64 and does not deploy anything.
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: scripts/package-release-windows.sh [options]

Options:
  --build-dir DIR     CMake build directory (default: build/release)
  --output-dir DIR    Output directory (default: dist)
  --version TEXT      Release version label (default: git describe)
  --help              Show this help

Run from an MSYS2 UCRT64 shell. Requires cmake, ldd, 7z, git, and sha256sum
from the MSYS2 environment and the CMake build already completed.
EOF
}

build_dir="build/release"
output_dir="dist"
version=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir)
            build_dir="${2:?--build-dir requires a value}"
            shift 2
            ;;
        --output-dir)
            output_dir="${2:?--output-dir requires a value}"
            shift 2
            ;;
        --version)
            version="${2:?--version requires a value}"
            shift 2
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) ;;
    *)
        echo "This packaging script must run on Windows (MSYS2 UCRT64)." >&2
        exit 1
        ;;
esac
if [ "$(uname -m)" != "x86_64" ]; then
    echo "This packaging script targets x86_64, found $(uname -m)." >&2
    exit 1
fi
export PATH="/ucrt64/bin:/mingw64/bin:$PATH"
for tool in cmake ldd 7z git sha256sum; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Required tool not found on PATH: $tool" >&2
        exit 1
    fi
done

binary_source="$build_dir/dcms-server.exe"
if [ ! -f "$binary_source" ]; then
    echo "Missing executable: $binary_source" >&2
    exit 1
fi

if [ -z "$version" ]; then
    version="$(git describe --tags --always --dirty 2>/dev/null || echo unknown)"
fi

mkdir -p "$output_dir"
stage="$output_dir/dcms-windows-x86_64"
archive="$output_dir/dcms-windows-x86_64.zip"
checksum="$archive.sha256"

rm -rf "$stage" "$archive" "$checksum"
cmake --install "$build_dir" --prefix "$stage" --component dcms >/dev/null

# dcms-sim is a development tool, not part of the production server.
rm -f "$stage/bin/dcms-sim.exe"

binary="$stage/bin/dcms-server.exe"
for required in \
    "$binary" \
    "$stage/share/dcms/frontend/index.html" \
    "$stage/share/dcms/frontend/login.html" \
    "$stage/share/dcms/frontend/assets/app.js" \
    "$stage/share/dcms/frontend/assets/login.js" \
    "$stage/share/dcms/frontend/css/app.css" \
    "$stage/share/dcms/frontend/guide/index.html" \
    "$stage/share/dcms/frontend/guide/manifest.json" \
    "$stage/share/dcms/frontend/guide/search-index.json" \
    "$stage/share/dcms/frontend/guide/guide.css" \
    "$stage/share/dcms/frontend/guide/guide.js" \
    "$stage/share/dcms/frontend/docs/index.html" \
    "$stage/share/dcms/guide-admin/index.html" \
    "$stage/share/dcms/guide-admin/manifest.json" \
    "$stage/share/dcms/guide-admin/search-index.json" \
    "$stage/share/dcms/content/scenarios/launch.json" \
    "$stage/share/dcms/scripts/transfer-db.py"; do
    if [ ! -e "$required" ]; then
        echo "Release is incomplete: $required is missing." >&2
        exit 1
    fi
done
for engine_dir in migrations-postgres migrations-sqlite; do
    if [ -z "$(find "$stage/share/dcms/$engine_dir" -maxdepth 1 -name '*.sql' -print -quit)" ]; then
        echo "Release is incomplete: $engine_dir has no database migrations." >&2
        exit 1
    fi
done

for media_dir in \
    "$stage/share/dcms/frontend/guide/screenshots" \
    "$stage/share/dcms/frontend/guide/media" \
    "$stage/share/dcms/guide-admin/screenshots" \
    "$stage/share/dcms/guide-admin/media"; do
    if [ ! -d "$media_dir" ] || [ -z "$(find "$media_dir" -maxdepth 1 -type f -print -quit)" ]; then
        echo "Release is incomplete: $media_dir has no guide media." >&2
        exit 1
    fi
done

export PATH="/ucrt64/bin:/mingw64/bin:$PATH"
ldd_output="$(ldd "$binary")"
if printf '%s\n' "$ldd_output" | grep -q 'not found'; then
    echo "The packaged binary has unresolved shared libraries:" >&2
    printf '%s\n' "$ldd_output" >&2
    exit 1
fi

manifest_dlls="$(mktemp)"
verify_err="$(mktemp)"
trap 'rm -f "$manifest_dlls" "$verify_err"' EXIT
dll_count=0

while IFS= read -r dll_path; do
    [ -n "$dll_path" ] || continue
    lower="$(printf '%s' "$dll_path" | tr 'A-Z' 'a-z')"
    case "$lower" in
        /c/windows/*)
            continue
            ;;
        /ucrt64/bin/*|/mingw64/bin/*|/usr/bin/*|/c/msys64/ucrt64/bin/*|/c/msys64/mingw64/bin/*|/c/msys64/usr/bin/*)
            dll_name="$(basename "$dll_path")"
            if [ ! -f "$stage/bin/$dll_name" ]; then
                cp "$dll_path" "$stage/bin/$dll_name"
                printf '%-36s %s\n' "$dll_name" "$dll_path" >> "$manifest_dlls"
                dll_count=$((dll_count + 1))
            fi
            ;;
        *)
            echo "Unexpected DLL dependency outside the MSYS2 toolchain: $dll_path" >&2
            exit 1
            ;;
    esac
done < <(printf '%s\n' "$ldd_output" | awk '/=> \// {print $3} /^\// {print $1}')

# Confirm the staged binary starts using only its bundled DLLs plus Windows.
if ! (export PATH="/c/Windows/System32:/c/Windows"; "$binary" --help >/dev/null 2>"$verify_err"); then
    echo "The packaged binary failed to start with its bundled DLLs:" >&2
    cat "$verify_err" >&2
    exit 1
fi

commit="$(git rev-parse HEAD 2>/dev/null || echo unknown)"
commit_date="$(git show -s --format=%cI HEAD 2>/dev/null || date -u +%Y-%m-%dT%H:%M:%SZ)"
compiler="$(g++ --version 2>/dev/null | head -n1 || echo unknown)"
cmake_version="$(cmake --version 2>/dev/null | head -n1 || echo unknown)"
ninja_version="$(ninja --version 2>/dev/null || echo unknown)"
drogon_version="$(awk '/drogonframework\/drogon/ {found=1} found && /GIT_TAG/ {print $2; exit}' CMakeLists.txt 2>/dev/null | tr -d '\r' || echo unknown)"
run_url=""
if [ -n "${GITHUB_RUN_ID:-}" ]; then
    run_url="${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-unknown}/actions/runs/${GITHUB_RUN_ID}"
fi

{
    echo "DCMS release: $version"
    echo "Git commit: $commit"
    echo "Commit date: $commit_date"
    echo "Build host: Windows $(uname -srm) (MSYS2 UCRT64)"
    echo "Architecture: x86_64"
    echo "Compiler: $compiler"
    echo "C++ standard: C++17"
    echo "Build configuration: Release"
    echo "CMake: $cmake_version"
    echo "Ninja: $ninja_version"
    echo "Drogon: $drogon_version (statically linked)"
    echo "Trantor: bundled with Drogon (statically linked)"
    echo "Database backends: PostgreSQL 18 and SQLite 3"
    echo "Bundled runtime DLLs: $dll_count"
    echo "Target platform: Windows 10 or 11 x86_64 with the Universal C Runtime"
    if [ -n "$run_url" ]; then
        echo "GitHub Actions run: $run_url"
    fi
    echo
    echo "Contents:"
    echo "  bin/dcms-server.exe"
    echo "  bin/*.dll"
    echo "  share/dcms/frontend"
    echo "  share/dcms/migrations-postgres"
    echo "  share/dcms/migrations-sqlite"
    echo "  share/dcms/content"
    echo "  share/dcms/scripts/transfer-db.py"
    echo "  RUNTIME-DEPENDENCIES.txt"
    echo "  verify-runtime.cmd"
} > "$stage/BUILD-INFO.txt"

{
    echo "Runtime dependencies for dcms-server.exe"
    echo "========================================="
    echo
    echo "Built on: Windows $(uname -srm) (MSYS2 UCRT64)"
    echo "Target: Windows 10 or 11 x86_64 with the Universal C Runtime (UCRT),"
    echo "which is included with Windows 10 and 11."
    echo
    echo "Linked statically into the executable:"
    echo "  Drogon $drogon_version, trantor"
    echo
    echo "All non-system runtime DLLs are bundled next to dcms-server.exe in"
    echo "bin/. No Visual C++ redistributable, MinGW, MSYS2, or PostgreSQL client"
    echo "installation is required on the target host. The same executable runs"
    echo "on either database backend:"
    echo "  PostgreSQL 18 (network database server; libpq is bundled)"
    echo "  SQLite 3 (embedded; libsqlite3 is bundled)"
    echo
    echo "Bundled DLLs:"
    printf '%-36s %s\n' "Library" "Source path at build time"
    sort "$manifest_dlls" 2>/dev/null || true
    echo
    echo "Install layout (extract dcms-windows-x86_64.zip to a directory such as C:\\):"
    echo "  <prefix>\\bin\\dcms-server.exe"
    echo "  <prefix>\\bin\\*.dll"
    echo "  <prefix>\\share\\dcms\\frontend"
    echo "  <prefix>\\share\\dcms\\migrations-postgres"
    echo "  <prefix>\\share\\dcms\\migrations-sqlite"
    echo "  <prefix>\\share\\dcms\\content"
    echo "  <prefix>\\share\\dcms\\scripts\\transfer-db.py"
    echo
    echo "Required environment at minimum (PostgreSQL):"
    echo "  DCMS_DATABASE_URL=postgresql://user:password@host:5432/dcms"
    echo "  DCMS_MIGRATIONS_DIR=<prefix>\\share\\dcms\\migrations-postgres"
    echo
    echo "Or with SQLite (single node, no database service):"
    echo "  DCMS_DATABASE_PATH=<prefix>\\data\\dcms.db"
    echo "  DCMS_MIGRATIONS_DIR=<prefix>\\share\\dcms\\migrations-sqlite"
    echo
    echo "Common environment:"
    echo "  DCMS_MFA_KEY=<64 hexadecimal characters>"
    echo "  DCMS_STATIC_DIR=<prefix>\\share\\dcms\\frontend"
    echo "  DCMS_CONTENT_DIR=<prefix>\\share\\dcms\\content"
    echo
    echo "Apply migrations with the engine's migration directory selected:"
    echo "  dcms-server.exe --migrate"
    echo "before starting the server."
} > "$stage/RUNTIME-DEPENDENCIES.txt"

cat > "$stage/verify-runtime.cmd" <<'EOF'
@echo off
setlocal
cd /d "%~dp0"
if not exist "bin\dcms-server.exe" (
    echo Missing bin\dcms-server.exe>&2
    exit /b 1
)
bin\dcms-server.exe --help >nul
if errorlevel 1 (
    echo dcms-server.exe failed to start. Re-extract the archive and check bin\ DLLs.>&2
    exit /b 1
)
echo All bundled DLLs loaded and dcms-server.exe --help succeeded.
EOF

(
    cd "$output_dir"
    rm -f dcms-windows-x86_64.zip
    7z a -tzip -bso0 -bsp0 dcms-windows-x86_64.zip dcms-windows-x86_64 >/dev/null
    sha256sum dcms-windows-x86_64.zip > dcms-windows-x86_64.zip.sha256
)

cat > "$output_dir/RELEASE-NOTES.md" <<EOF
# DCMS $version - Windows x86_64

Native Windows x86_64 release built from commit \`$commit\`. The same binary
supports PostgreSQL 18 and SQLite 3, and bundles every non-system DLL in
\`bin/\`.

- Build host: Windows $(uname -srm) (MSYS2 UCRT64)
- Compiler: $compiler
- Build configuration: Release (C++17)
- Drogon: $drogon_version, statically linked
- Runtime requirements: Windows 10 or 11 x86_64; no MSYS2, MinGW, or compiler
  is needed on the target machine

## Download from PowerShell

\`\`\`powershell
\$Version = "$version"
\$Dir = Join-Path \$env:TEMP "dcms-\$Version"
New-Item -ItemType Directory -Force \$Dir | Out-Null
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/\$Version/dcms-windows-x86_64.zip" -OutFile "\$Dir\dcms-windows-x86_64.zip"
Invoke-WebRequest "https://github.com/biszdevelopers/dev-coins/releases/download/\$Version/dcms-windows-x86_64.zip.sha256" -OutFile "\$Dir\dcms-windows-x86_64.zip.sha256"
\`\`\`

\`curl.exe\`, the browser release page, and \`gh release download $version\` also
work. In Git Bash or MSYS2, verify with
\`sha256sum -c dcms-windows-x86_64.zip.sha256\`.

## Verify and extract

Compare the expected hash in \`dcms-windows-x86_64.zip.sha256\` with:

\`\`\`powershell
(Get-FileHash .\\dcms-windows-x86_64.zip -Algorithm SHA256).Hash
Expand-Archive -LiteralPath .\\dcms-windows-x86_64.zip -DestinationPath C:\\
C:\\dcms-windows-x86_64\\verify-runtime.cmd
type C:\\dcms-windows-x86_64\\BUILD-INFO.txt
type C:\\dcms-windows-x86_64\\RUNTIME-DEPENDENCIES.txt
\`\`\`

## Run with SQLite

\`\`\`powershell
cd C:\\dcms-windows-x86_64
\$root = (Get-Location).Path
New-Item -ItemType Directory -Force "\$root\\data" | Out-Null
\$bytes = New-Object byte[] 32
[System.Security.Cryptography.RandomNumberGenerator]::Create().GetBytes(\$bytes)
\$env:DCMS_MFA_KEY = (\$bytes | ForEach-Object { \$_.ToString('x2') }) -join ''
\$env:DCMS_DATABASE_PATH = "\$root\\data\\dcms.db"
\$env:DCMS_MIGRATIONS_DIR = "\$root\\share\\dcms\\migrations-sqlite"
\$env:DCMS_STATIC_DIR = "\$root\\share\\dcms\\frontend"
\$env:DCMS_CONTENT_DIR = "\$root\\share\\dcms\\content"
.\\bin\\dcms-server.exe --migrate
\$env:DCMS_ADMIN_PASSWORD = '<a-long-unique-password>'
.\\bin\\dcms-server.exe --add-admin admin "Administrator"
.\\bin\\dcms-server.exe
\`\`\`

Keep \`DCMS_MFA_KEY\` stable in a secret store; rotating it invalidates MFA
enrollments. For a production service set \`DCMS_ENV=production\`,
\`DCMS_COOKIE_SECURE=true\`, and terminate TLS at a reverse proxy.

## Run with PostgreSQL

\`\`\`powershell
cd C:\\dcms-windows-x86_64
\$root = (Get-Location).Path
\$env:DCMS_DATABASE_URL = "postgresql://dcms:secret@127.0.0.1:5432/dcms"
\$env:DCMS_MIGRATIONS_DIR = "\$root\\share\\dcms\\migrations-postgres"
\$env:DCMS_STATIC_DIR = "\$root\\share\\dcms\\frontend"
\$env:DCMS_CONTENT_DIR = "\$root\\share\\dcms\\content"
\$env:DCMS_MFA_KEY = '<64 hexadecimal characters>'
.\\bin\\dcms-server.exe --migrate
.\\bin\\dcms-server.exe
\`\`\`

The workflow never connects to a production server; installation and service
management are manual. See the repository's \`docs/DEPLOYMENT.md\` for the full
Linux and Windows runbooks.
EOF

echo "Packaged $archive"
cat "$output_dir/dcms-windows-x86_64.zip.sha256"
