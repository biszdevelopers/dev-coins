#requires -Version 5.1
# Create a custom-format pg_dump backup of the configured DCMS database.
# Usage: powershell -File scripts/db-backup.ps1 [output-directory]
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$OutputDir = '',
    [switch]$Help
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$envFile = Join-Path $root '.env'

if ($Help) {
    Write-Host 'Usage: scripts/db-backup.ps1 [output-directory]'
    Write-Host 'Reads DCMS_DATABASE_URL / DCMS_DB_* from .env or the environment.'
    exit 0
}

$map = @{}
if (Test-Path -LiteralPath $envFile -PathType Leaf) {
    foreach ($line in [System.IO.File]::ReadAllLines($envFile)) {
        $t = $line.Trim()
        if ($t.Length -eq 0 -or $t.StartsWith('#')) { continue }
        $idx = $t.IndexOf('=')
        if ($idx -lt 1) { continue }
        $map[$t.Substring(0, $idx).Trim()] = $t.Substring($idx + 1).Trim()
    }
}

function Get-Setting([string]$Name, [string]$Default) {
    $value = [Environment]::GetEnvironmentVariable($Name, 'Process')
    if (-not [string]::IsNullOrEmpty($value)) { return $value }
    if ($map.ContainsKey($Name) -and -not [string]::IsNullOrEmpty([string]$map[$Name])) { return [string]$map[$Name] }
    return $Default
}

function Find-PgTool([string]$Name) {
    $configured = Get-Setting 'DCMS_PG_BIN' ''
    if (-not [string]::IsNullOrEmpty($configured)) {
        $candidate = Join-Path $configured ($Name + '.exe')
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    }
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($null -ne $cmd) { return $cmd.Source }
    if (Test-Path -LiteralPath 'C:\Program Files\PostgreSQL' -PathType Container) {
        $dirs = Get-ChildItem -LiteralPath 'C:\Program Files\PostgreSQL' -Directory | Sort-Object Name -Descending
        foreach ($dir in $dirs) {
            $candidate = Join-Path $dir.FullName ('bin\' + $Name + '.exe')
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }
    return $null
}

$pgDump = Find-PgTool 'pg_dump'
if ($null -eq $pgDump) { throw 'pg_dump was not found. Install PostgreSQL client tools or set DCMS_PG_BIN.' }

$url = Get-Setting 'DCMS_DATABASE_URL' ''
if ([string]::IsNullOrEmpty($url)) {
    $password = Get-Setting 'DCMS_DB_PASSWORD' ''
    if ([string]::IsNullOrEmpty($password)) { throw 'DCMS_DATABASE_URL or DCMS_DB_PASSWORD is required.' }
    $user = Get-Setting 'DCMS_DB_USER' 'dcms'
    $hostValue = Get-Setting 'DCMS_DB_HOST' '127.0.0.1'
    $port = Get-Setting 'DCMS_DB_PORT' '55432'
    $name = Get-Setting 'DCMS_DB_NAME' 'dcms'
    $escaped = [Uri]::EscapeDataString($password)
    $url = "postgresql://$user`:$escaped@$hostValue`:$port/$name"
}

# Never pass the password as an argv entry; it is visible in the process list.
$dbUri = [Uri]$url
$userInfo = @($dbUri.UserInfo -split ':', 2)
$safeUrl = $url
if ($userInfo.Count -eq 2 -and -not [string]::IsNullOrEmpty($userInfo[1])) {
    $env:PGPASSWORD = [Uri]::UnescapeDataString($userInfo[1])
    $safeUrl = $url -replace [Regex]::Escape(':' + $userInfo[1] + '@'), '@'
}

if ([string]::IsNullOrEmpty($OutputDir)) {
    $OutputDir = Get-Setting 'DCMS_BACKUP_DIR' (Join-Path $root 'backups')
}
if (-not [System.IO.Path]::IsPathRooted($OutputDir)) {
    $OutputDir = Join-Path $root $OutputDir
}
[void][System.IO.Directory]::CreateDirectory($OutputDir)
if ($env:OS -eq 'Windows_NT') {
    # Dumps contain password hashes and MFA ciphertext; drop inherited access.
    & icacls $OutputDir '/inheritance:r' '/grant:r' "$($env:USERNAME):(OI)(CI)F" | Out-Null
}
$stamp = (Get-Date).ToUniversalTime().ToString('yyyyMMddTHHmmssfffZ')
$outFile = Join-Path $OutputDir ("dcms-$stamp-" + $PID + '.dump')

Write-Host "db-backup: writing $outFile"
& $pgDump '--format=custom' '--no-owner' '--no-privileges' '--no-password' '--file' $outFile '--dbname' $safeUrl
if ($LASTEXITCODE -ne 0) {
    if (Test-Path -LiteralPath $outFile) { Remove-Item -LiteralPath $outFile -Force }
    throw "pg_dump failed with exit code $LASTEXITCODE; no backup was kept."
}
$info = Get-Item -LiteralPath $outFile
if ($info.Length -le 0) {
    Remove-Item -LiteralPath $outFile -Force
    throw 'pg_dump produced an empty file; no backup was kept.'
}
Write-Host "db-backup: wrote $($info.Length) bytes to $outFile"
