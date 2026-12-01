#requires -Version 5.1
# Scan repository text files for obvious credential patterns.
# Prints only file locations, never the matched values.
[CmdletBinding()]
param()

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$patterns = @(
    'AKIA[0-9A-Z]{16}',
    '-----BEGIN (RSA |EC |OPENSSH |PGP )?PRIVATE KEY-----',
    'gh[pousr]_[A-Za-z0-9]{20,}',
    'github_pat_[A-Za-z0-9_]{20,}',
    'xox[baprs]-[A-Za-z0-9-]{10,}',
    'AIza[0-9A-Za-z_-]{35}',
    'sk-[A-Za-z0-9]{24,}'
)
$skipDirs = @('.git', '.build', '.local', 'node_modules', 'assets', 'backups')
$binaryExtensions = @(
    '.exe', '.dll', '.lib', '.a', '.obj', '.o', '.pdb', '.ilk', '.class',
    '.png', '.jpg', '.jpeg', '.gif', '.ico', '.webp', '.bmp', '.tif', '.tiff',
    '.zip', '.gz', '.zst', '.7z', '.tar', '.pdf', '.woff', '.woff2', '.ttf',
    '.eot', '.mp3', '.mp4', '.mov', '.avi', '.dump', '.backup'
)
$skipNames = @('.env', 'pnpm-lock.yaml', 'package-lock.json', 'yarn.lock', 'LICENSE')

$findings = New-Object System.Collections.ArrayList
$files = Get-ChildItem -LiteralPath $root -Recurse -File -Force -ErrorAction SilentlyContinue
foreach ($file in $files) {
    $relative = $file.FullName.Substring($root.Length).TrimStart('\', '/')
    $parts = $relative -split '[\\/]'
    $skip = $false
    foreach ($part in $parts) {
        if ($skipDirs -contains $part) { $skip = $true; break }
    }
    if ($skip) { continue }
    if ($file.Length -gt 2MB) { continue }
    if ($skipNames -contains $file.Name) { continue }
    if ($file.Name -like '.env.*' -and $file.Name -ne '.env.example') { continue }
    if ($file.Name -like '*.log') { continue }
    if ($binaryExtensions -contains $file.Extension.ToLowerInvariant()) { continue }

    $text = ''
    try {
        $text = [System.IO.File]::ReadAllText($file.FullName)
    } catch {
        continue
    }
    if ($text.IndexOf([char]0) -ge 0) { continue }
    $lines = $text -split "`r?`n"
    for ($i = 0; $i -lt $lines.Length; $i++) {
        foreach ($pattern in $patterns) {
            if ($lines[$i] -match $pattern) {
                [void]$findings.Add(('{0}:{1}' -f $relative, ($i + 1)))
                break
            }
        }
    }
}

if ($findings.Count -gt 0) {
    Write-Host 'secret-scan: potential credential material found in:' -ForegroundColor Red
    foreach ($finding in $findings) { Write-Host "  $finding" }
    Write-Host 'Inspect these files locally. Do not paste matched values into CI logs.' -ForegroundColor Red
    exit 1
}

Write-Host 'secret-scan: no obvious credential patterns found.' -ForegroundColor Green
