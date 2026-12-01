#requires -Version 5.1
# Best-effort dependency license inventory for Node and discoverable C++ deps.
# Output: TSV with columns component, version, license, source.
[CmdletBinding()]
param()

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$rows = New-Object System.Collections.ArrayList
$index = @{}

function Normalize-License($Value) {
    if ($null -eq $Value) { return 'UNKNOWN' }
    if ($Value -is [string]) { if ([string]::IsNullOrWhiteSpace($Value)) { return 'UNKNOWN' }; return $Value }
    if ($Value -is [System.Array]) {
        $parts = @()
        foreach ($item in $Value) { $parts += (Normalize-License $item) }
        return ($parts -join ' OR ')
    }
    if ($Value.PSObject.Properties.Name -contains 'type') { return [string]$Value.type }
    return 'UNKNOWN'
}

function Add-Component([string]$Name, [string]$Version, $License, [string]$Source) {
    $key = "$Name|$Version"
    $normalized = Normalize-License $License
    if ($index.ContainsKey($key)) {
        $row = $rows[$index[$key]]
        if ($row[2] -eq 'UNKNOWN' -and $normalized -ne 'UNKNOWN') { $row[2] = $normalized }
        return
    }
    $index[$key] = $rows.Count
    [void]$rows.Add(@($Name, $Version, $normalized, $Source))
}

function Read-PackageJson([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $null }
    return (Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json)
}

function Scan-NodeModules([string]$Base, [string]$Label) {
    $modules = Join-Path $Base 'node_modules'
    if (-not (Test-Path -LiteralPath $modules -PathType Container)) {
        Write-Warning "license-inventory: $modules not installed; declared dependencies are marked UNKNOWN."
        return
    }
    $entries = Get-ChildItem -LiteralPath $modules -Directory -Force -ErrorAction SilentlyContinue
    foreach ($entry in $entries) {
        if ($entry.Name.StartsWith('.')) { continue }
        if ($entry.Name.StartsWith('@')) {
            $children = Get-ChildItem -LiteralPath $entry.FullName -Directory -Force -ErrorAction SilentlyContinue
            foreach ($child in $children) {
                $pkg = Read-PackageJson (Join-Path $child.FullName 'package.json')
                if ($null -ne $pkg) {
                    $name = $child.Name
                    if ($pkg.PSObject.Properties.Name -contains 'name') { $name = [string]$pkg.name }
                    $license = $null
                    if ($pkg.PSObject.Properties.Name -contains 'license') { $license = $pkg.license }
                    if ($null -eq $license -and $pkg.PSObject.Properties.Name -contains 'licenses') { $license = $pkg.licenses }
                    Add-Component $name ([string]$pkg.version) $license "$Label/node_modules"
                }
            }
            continue
        }
        $pkg = Read-PackageJson (Join-Path $entry.FullName 'package.json')
        if ($null -ne $pkg) {
            $name = $entry.Name
            if ($pkg.PSObject.Properties.Name -contains 'name') { $name = [string]$pkg.name }
            $license = $null
            if ($pkg.PSObject.Properties.Name -contains 'license') { $license = $pkg.license }
            if ($null -eq $license -and $pkg.PSObject.Properties.Name -contains 'licenses') { $license = $pkg.licenses }
            Add-Component $name ([string]$pkg.version) $license "$Label/node_modules"
        }
    }
}

foreach ($pair in @(@($root, 'root'), @((Join-Path $root 'frontend'), 'frontend'))) {
    $base = $pair[0]
    $label = $pair[1]
    $pkgPath = Join-Path $base 'package.json'
    $pkg = Read-PackageJson $pkgPath
    if ($null -eq $pkg) { continue }
    $declared = @{}
    if ($pkg.PSObject.Properties.Name -contains 'dependencies') {
        foreach ($p in $pkg.dependencies.PSObject.Properties) { $declared[$p.Name] = [string]$p.Value }
    }
    if ($pkg.PSObject.Properties.Name -contains 'devDependencies') {
        foreach ($p in $pkg.devDependencies.PSObject.Properties) { $declared[$p.Name] = [string]$p.Value }
    }
    foreach ($name in $declared.Keys) {
        Add-Component $name $declared[$name] 'UNKNOWN' "$label/package.json (declared)"
    }
    Scan-NodeModules $base $label
}

$vcpkgPath = Join-Path $root 'vcpkg.json'
if (Test-Path -LiteralPath $vcpkgPath -PathType Leaf) {
    $manifest = Get-Content -LiteralPath $vcpkgPath -Raw | ConvertFrom-Json
    foreach ($dep in $manifest.dependencies) {
        if ($dep -is [string]) {
            Add-Component $dep 'manifest' 'UNKNOWN' 'vcpkg.json'
        } else {
            $features = ''
            if ($dep.PSObject.Properties.Name -contains 'features') { $features = ' features=' + ($dep.features -join ',') }
            Add-Component ([string]$dep.name) 'manifest' 'UNKNOWN' ("vcpkg.json" + $features)
        }
    }
}

$cmakePath = Join-Path $root 'CMakeLists.txt'
if (Test-Path -LiteralPath $cmakePath -PathType Leaf) {
    $text = Get-Content -LiteralPath $cmakePath -Raw
    $repos = [regex]::Matches($text, 'GIT_REPOSITORY\s+(\S+)')
    $tags = [regex]::Matches($text, 'GIT_TAG\s+(\S+)')
    for ($i = 0; $i -lt $repos.Count; $i++) {
        $repo = $repos[$i].Groups[1].Value
        $name = $repo.TrimEnd('/') -replace '^.*/', '' -replace '\.git$', ''
        $tag = 'UNKNOWN'
        if ($i -lt $tags.Count) { $tag = $tags[$i].Groups[1].Value }
        Add-Component $name $tag 'UNKNOWN' 'CMakeLists.txt FetchContent'
    }
    $packages = [regex]::Matches($text, 'find_package\(([A-Za-z0-9_]+)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
    foreach ($pkgName in $packages) {
        Add-Component $pkgName 'system' 'UNKNOWN' 'CMakeLists.txt find_package'
    }
}

Write-Output ("component`tversion`tlicense`tsource")
$sorted = $rows | Sort-Object { $_[0] }, { $_[1] }
foreach ($row in $sorted) {
    Write-Output (($row | ForEach-Object { [string]$_ }) -join "`t")
}
Write-Warning 'license-inventory: UNKNOWN entries require manual review; this is not legal advice.'
