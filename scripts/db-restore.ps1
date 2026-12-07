#requires -Version 5.1
# Restore a custom-format DCMS backup. Destructive: requires -Force.
# Usage: powershell -File scripts/db-restore.ps1 <backup> -Force
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$Backup = '',
    [Parameter(Position = 1, ValueFromRemainingArguments = $true)]
    [string[]]$Arguments = @(),
    [switch]$Force,
    [switch]$Help
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$envFile = Join-Path $root '.env'

if ($Help) {
    Write-Host 'Usage: scripts/db-restore.ps1 <backup> -Force'
    Write-Host 'Reads DCMS_DATABASE_URL / DCMS_DB_* from .env or the environment.'
    exit 0
}

$confirmed = [bool]$Force
foreach ($a in $Arguments) {
    if ($a -eq '--yes' -or $a -eq '--force' -or $a -eq '-y') { $confirmed = $true }
}
if (-not $confirmed) {
    throw 'Destructive restore. Rerun with -Force after verifying the backup file.'
}
if ([string]::IsNullOrEmpty($Backup)) {
    throw 'Missing backup file. Usage: scripts/db-restore.ps1 <backup> -Force'
}
if (-not (Test-Path -LiteralPath $Backup -PathType Leaf)) {
    throw "Backup file not found: $Backup"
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

$pgRestore = Find-PgTool 'pg_restore'
if ($null -eq $pgRestore) { throw 'pg_restore was not found. Install PostgreSQL client tools or set DCMS_PG_BIN.' }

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

Write-Host "db-restore: dropping and restoring objects from $Backup"
& $pgRestore '--clean' '--if-exists' '--no-owner' '--no-privileges' '--no-password' '--dbname' $safeUrl $Backup
if ($LASTEXITCODE -ne 0) {
    throw "pg_restore failed with exit code $LASTEXITCODE. The database may be partially restored."
}
Write-Host 'db-restore: restore completed.'
