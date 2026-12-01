#!/usr/bin/env bash
# Scan repository text files for obvious credential patterns.
# Prints only file locations, never the matched values.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [ -x /usr/bin/find ]; then
    FIND_BIN=/usr/bin/find
else
    FIND_BIN=find
fi

PATTERN='AKIA[0-9A-Z]{16}|-----BEGIN (RSA |EC |OPENSSH |PGP )?PRIVATE KEY-----|gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}|xox[baprs]-[A-Za-z0-9-]{10,}|AIza[0-9A-Za-z_-]{35}|sk-[A-Za-z0-9]{24,}'

if command -v rg >/dev/null 2>&1; then
    set +e
    FOUND="$(rg -l --hidden \
        --glob '!.git/**' \
        --glob '!.build/**' \
        --glob '!.local/**' \
        --glob '!node_modules/**' \
        --glob '!frontend/node_modules/**' \
        --glob '!frontend/public/assets/**' \
        --glob '!backups/**' \
        --glob '!**/*.md' \
        --glob '!**/*.lock' \
        --glob '!pnpm-lock.yaml' \
        --glob '!.env' \
        --glob '!.env.*' \
        --glob '!LICENSE' \
        --glob '!*.log' \
        -e "$PATTERN" "$ROOT" 2>/dev/null)"
    rc=$?
    set -e
    if [ "$rc" -gt 1 ]; then
        echo "secret-scan: ripgrep failed with exit code $rc" >&2
        exit 2
    fi
else
    echo "secret-scan: ripgrep not found; falling back to grep (slower)." >&2
    FOUND="$(
        "$FIND_BIN" "$ROOT" \
            \( -name .git -o -name .build -o -name .local -o -name node_modules -o -name assets -o -name backups \) -prune -o \
            -type f \
            ! -name '*.md' \
            ! -name '*.lock' \
            ! -name 'pnpm-lock.yaml' \
            ! -name '.env' \
            ! -name '.env.*' \
            ! -name '*.log' \
            ! -name 'LICENSE' \
            -print0 |
        while IFS= read -r -d '' file; do
            set +e
            grep -IlE "$PATTERN" "$file" >/dev/null 2>&1
            rc=$?
            set -e
            if [ "$rc" -eq 0 ]; then
                printf '%s\n' "$file"
            elif [ "$rc" -gt 1 ]; then
                echo "secret-scan: grep failed while reading $file" >&2
                exit 2
            fi
        done
    )"
fi

if [ -n "${FOUND//[$'\r\n']/}" ]; then
    echo "secret-scan: potential credential material found in:" >&2
    printf '%s\n' "$FOUND" | sed "s|^${ROOT}/||" | sed '/^$/d' >&2
    echo "Inspect these files locally. Do not paste matched values into CI logs." >&2
    exit 1
fi

echo "secret-scan: no obvious credential patterns found."
