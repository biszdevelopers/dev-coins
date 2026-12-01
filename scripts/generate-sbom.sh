#!/usr/bin/env bash
# Honest partial CycloneDX SBOM generator.
# It emits only what can be discovered from manifests and CMake FetchContent.
# It does not claim a complete transitive dependency graph.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$ROOT/.local/sbom.cdx.json}"

if ! command -v node >/dev/null 2>&1; then
    echo "generate-sbom: node is required." >&2
    exit 1
fi

node - "$ROOT" "$OUT" <<'NODE'
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const root = process.argv[2];
const out = process.argv[3];
const components = [];
const seen = new Set();

function readJson(file) {
    try { return JSON.parse(fs.readFileSync(file, 'utf8')); } catch { return null; }
}
function add(component) {
    const key = `${component.name}|${component.version}|${component.type}`;
    if (seen.has(key)) return;
    seen.add(key);
    components.push(component);
}
function npmComponent(name, version, source) {
    add({
        type: 'library',
        name,
        version: version || 'UNKNOWN',
        purl: version && !version.includes('*') && !version.startsWith('^') && !version.startsWith('~')
            ? `pkg:npm/${name}@${version}`
            : undefined,
        properties: [
            { name: 'dcms:source', value: source },
            { name: 'dcms:version-resolved', value: version && !version.match(/^[~^*<>=]/) ? 'declared-exact' : 'range' }
        ]
    });
}

for (const [base, label] of [[root, 'root'], [path.join(root, 'frontend'), 'frontend']]) {
    const pkg = readJson(path.join(base, 'package.json'));
    if (!pkg) continue;
    for (const [name, version] of Object.entries({ ...(pkg.dependencies || {}), ...(pkg.devDependencies || {}) })) {
        npmComponent(name, version, `${label}/package.json`);
    }
}

const vcpkg = readJson(path.join(root, 'vcpkg.json'));
if (vcpkg) {
    for (const dep of vcpkg.dependencies || []) {
        const name = typeof dep === 'string' ? dep : dep.name;
        const features = typeof dep === 'string' ? [] : (dep.features || []);
        add({
            type: 'library',
            name,
            version: 'manifest',
            properties: [
                { name: 'dcms:source', value: 'vcpkg.json' },
                { name: 'dcms:features', value: features.join(',') }
            ]
        });
    }
}

const cmakePath = path.join(root, 'CMakeLists.txt');
if (fs.existsSync(cmakePath)) {
    const text = fs.readFileSync(cmakePath, 'utf8');
    const repos = [...text.matchAll(/GIT_REPOSITORY\s+(\S+)/g)].map(m => m[1]);
    const tags = [...text.matchAll(/GIT_TAG\s+(\S+)/g)].map(m => m[1]);
    repos.forEach((repo, i) => {
        const name = repo.replace(/\/$/, '').split('/').pop().replace(/\.git$/, '');
        add({
            type: 'library',
            name,
            version: tags[i] || 'UNKNOWN',
            properties: [
                { name: 'dcms:source', value: `CMake FetchContent ${repo}` },
                { name: 'dcms:version-resolved', value: 'pinned-tag' }
            ]
        });
    });
    const packages = [...text.matchAll(/find_package\(([A-Za-z0-9_]+)/g)].map(m => m[1]);
    for (const name of [...new Set(packages)]) {
        add({
            type: 'library',
            name,
            version: 'system',
            properties: [{ name: 'dcms:source', value: 'CMakeLists.txt find_package' }]
        });
    }
}

const bom = {
    bomFormat: 'CycloneDX',
    specVersion: '1.5',
    serialNumber: `urn:uuid:${crypto.randomUUID()}`,
    version: 1,
    metadata: {
        timestamp: new Date().toISOString(),
        tools: [{ vendor: 'DCMS', name: 'scripts/generate-sbom.sh', version: '1' }],
        component: { type: 'application', name: 'dcms', version: '1.0.0' },
        properties: [
            { name: 'dcms:sbom:completeness', value: 'partial' },
            { name: 'dcms:sbom:note', value: 'Manifests and CMake FetchContent only; transitive C++ and system package versions are not resolved.' }
        ]
    },
    components: components.sort((a, b) => a.name.localeCompare(b.name) || String(a.version).localeCompare(String(b.version)))
};

fs.mkdirSync(path.dirname(out), { recursive: true });
fs.writeFileSync(out, JSON.stringify(bom, null, 2) + '\n');
console.error(`generate-sbom: wrote partial SBOM with ${components.length} component(s) to ${out}`);
NODE

echo "generate-sbom: partial SBOM written to $OUT (not a complete dependency graph)." >&2
