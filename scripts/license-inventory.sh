#!/usr/bin/env bash
# Best-effort dependency license inventory for Node and discoverable C++ deps.
# Output: TSV with columns component, version, license, source.
# UNKNOWN means the license was not discoverable; review it manually.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

echo -e "component\tversion\tlicense\tsource"

if [ -f package.json ] || [ -f frontend/package.json ]; then
    if ! command -v node >/dev/null 2>&1; then
        echo "license-inventory: node is required to inventory JavaScript dependencies." >&2
        exit 1
    fi
    node - "$ROOT" <<'NODE'
const fs = require('fs');
const path = require('path');
const root = process.argv[2];
const rows = [];
const rowIndex = new Map();

function readJson(file) {
    try { return JSON.parse(fs.readFileSync(file, 'utf8')); } catch { return null; }
}
function normalizeLicense(value) {
    if (!value) return 'UNKNOWN';
    if (typeof value === 'string') return value;
    if (typeof value === 'object' && value.type) return value.type;
    if (Array.isArray(value)) return value.map(normalizeLicense).join(' OR ');
    return 'UNKNOWN';
}
function add(name, version, license, source) {
    const key = `${name}\t${version}`;
    const normalized = normalizeLicense(license);
    if (rowIndex.has(key)) {
        const row = rows[rowIndex.get(key)];
        if (row[2] === 'UNKNOWN' && normalized !== 'UNKNOWN') row[2] = normalized;
        return;
    }
    rowIndex.set(key, rows.length);
    rows.push([name, version || 'UNKNOWN', normalized, source]);
}
function scanInstalled(base, label) {
    const modules = path.join(base, 'node_modules');
    if (!fs.existsSync(modules)) {
        console.error(`license-inventory: ${modules} not installed; declared dependencies are marked UNKNOWN.`);
        return;
    }
    const entries = fs.readdirSync(modules, { withFileTypes: true });
    for (const entry of entries) {
        if (!entry.isDirectory() && !entry.isSymbolicLink()) continue;
        if (entry.name.startsWith('.')) continue;
        if (entry.name.startsWith('@')) {
            const scope = path.join(modules, entry.name);
            let children = [];
            try { children = fs.readdirSync(scope, { withFileTypes: true }); } catch { continue; }
            for (const child of children) {
                if (!child.isDirectory() && !child.isSymbolicLink()) continue;
                const pkg = readJson(path.join(scope, child.name, 'package.json'));
                if (pkg) add(pkg.name || `${entry.name}/${child.name}`, pkg.version, pkg.license || pkg.licenses, `${label}/node_modules`);
            }
            continue;
        }
        const pkg = readJson(path.join(modules, entry.name, 'package.json'));
        if (pkg) add(pkg.name || entry.name, pkg.version, pkg.license || pkg.licenses, `${label}/node_modules`);
    }
}
for (const [base, label] of [[root, 'root'], [path.join(root, 'frontend'), 'frontend']]) {
    const pkgPath = path.join(base, 'package.json');
    if (!fs.existsSync(pkgPath)) continue;
    const pkg = readJson(pkgPath);
    if (!pkg) {
        console.error(`license-inventory: cannot parse ${pkgPath}`);
        process.exitCode = 1;
        continue;
    }
    for (const [name, version] of Object.entries({ ...(pkg.dependencies || {}), ...(pkg.devDependencies || {}) })) {
        add(name, version, 'UNKNOWN', `${label}/package.json (declared)`);
    }
    scanInstalled(base, label);
}
rows.sort((a, b) => a[0].localeCompare(b[0]) || String(a[1]).localeCompare(String(b[1])));
for (const row of rows) console.log(row.join('\t'));
NODE
fi

if [ -f vcpkg.json ]; then
    node - "$ROOT/vcpkg.json" <<'NODE'
const fs = require('fs');
const file = process.argv[2];
const manifest = JSON.parse(fs.readFileSync(file, 'utf8'));
for (const dep of manifest.dependencies || []) {
    const name = typeof dep === 'string' ? dep : dep.name;
    const features = typeof dep === 'string' ? '' : ` features=${(dep.features || []).join(',')}`;
    console.log([name, 'manifest', 'UNKNOWN', `vcpkg.json${features}`].join('\t'));
}
NODE
fi

if [ -f CMakeLists.txt ]; then
    awk '
        /GIT_REPOSITORY/ {
            repo=$0; sub(/^.*GIT_REPOSITORY[ \t]+/, "", repo); gsub(/[ \t]+$/, "", repo);
            name=repo; sub(/\/$/, "", name); sub(/^.*\//, "", name); sub(/\.git$/, "", name);
        }
        /GIT_TAG/ {
            tag=$0; sub(/^.*GIT_TAG[ \t]+/, "", tag); gsub(/[ \t]+$/, "", tag);
            if (name != "") { printf "%s\t%s\tUNKNOWN\tCMakeLists.txt FetchContent\n", name, tag; name=""; }
        }
    ' CMakeLists.txt
    grep -oE 'find_package\([A-Za-z0-9_]+' CMakeLists.txt 2>/dev/null | sed 's/find_package(//' | awk '!seen[$0]++' | while IFS= read -r pkg; do
        printf '%s\t%s\tUNKNOWN\tCMakeLists.txt find_package\n' "$pkg" "system"
    done
fi

echo "license-inventory: UNKNOWN entries require manual review; this is not legal advice." >&2
