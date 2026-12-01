#requires -Version 5.1
<#
.SYNOPSIS
    DCMS developer operations entry point for Windows.

.DESCRIPTION
    Local build, test, database and packaging commands for the DCMS project.
    This script only changes project-local state (.build, .local, .env). It
    never edits machine-wide settings and never installs global tools.

.EXAMPLE
    .\dcms.ps1 doctor

.EXAMPLE
    .\dcms.ps1 setup

.EXAMPLE
    .\dcms.ps1 db:reset -Force
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [string]$Command = 'help',

    [Parameter(Position = 1, ValueFromRemainingArguments = $true)]
    [string[]]$Arguments = @(),

    [switch]$Force,
    [switch]$Release
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$script:RepoRoot = $PSScriptRoot
$script:EnvFile = Join-Path $script:RepoRoot '.env'
$script:EnvExample = Join-Path $script:RepoRoot '.env.example'
$script:LocalDir = Join-Path $script:RepoRoot '.local'
$script:PgData = Join-Path $script:LocalDir 'pgdata'
$script:PgLog = Join-Path $script:LocalDir 'postgres.log'
$script:LogDir = Join-Path $script:LocalDir 'logs'
$script:MsysRoot = 'C:\msys64\ucrt64'
$script:UseRelease = [bool]$Release
$script:DotEnv = @{}
$script:DoctorFailures = 0
$script:DoctorWarnings = 0

foreach ($a in $Arguments) {
    if ($a -eq '--release' -or $a -eq '-Release') { $script:UseRelease = $true }
}

function Write-Info([string]$Message) { Write-Host $Message }
function Write-Ok([string]$Message) { Write-Host "[ OK ] $Message" -ForegroundColor Green }
function Write-Warn([string]$Message) { Write-Host "[WARN] $Message" -ForegroundColor Yellow }
function Write-Fail([string]$Message) { Write-Host "[FAIL] $Message" -ForegroundColor Red }
function Write-Step([string]$Message) { Write-Host "==> $Message" -ForegroundColor Cyan }

function Add-ProcessPath([string]$Directory) {
    if ([string]::IsNullOrWhiteSpace($Directory)) { return }
    if (-not (Test-Path -LiteralPath $Directory -PathType Container)) { return }
    $parts = @($env:PATH -split ';' | Where-Object { $_ -ne '' })
    foreach ($p in $parts) {
        if ($p.TrimEnd('\') -ieq $Directory.TrimEnd('\')) { return }
    }
    $env:PATH = $Directory + ';' + $env:PATH
}

function Get-CommandPath([string]$Name) {
    $cmd = Get-Command -Name $Name -ErrorAction SilentlyContinue
    if ($null -eq $cmd) { return $null }
    return $cmd.Source
}

function Require-Tool([string]$Name, [string]$Fix) {
    $path = Get-CommandPath $Name
    if ($null -eq $path) {
        throw "$Name was not found. $Fix"
    }
    return $path
}

function Read-DotEnvFile([string]$Path) {
    $map = @{}
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $map }
    foreach ($line in [System.IO.File]::ReadAllLines($Path)) {
        $trimmed = $line.Trim()
        if ($trimmed.Length -eq 0 -or $trimmed.StartsWith('#')) { continue }
        $idx = $trimmed.IndexOf('=')
        if ($idx -lt 1) { continue }
        $key = $trimmed.Substring(0, $idx).Trim()
        $value = $trimmed.Substring($idx + 1).Trim()
        if ($value.Length -ge 2) {
            $first = $value.Substring(0, 1)
            $last = $value.Substring($value.Length - 1, 1)
            if (($first -eq '"' -and $last -eq '"') -or ($first -eq "'" -and $last -eq "'")) {
                $value = $value.Substring(1, $value.Length - 2)
            }
        }
        $map[$key] = $value
    }
    return $map
}

function Import-DotEnvToProcess {
    param([switch]$Force)
    foreach ($key in $script:DotEnv.Keys) {
        $existing = [Environment]::GetEnvironmentVariable($key, 'Process')
        if ($Force -or [string]::IsNullOrEmpty($existing)) {
            [Environment]::SetEnvironmentVariable($key, $script:DotEnv[$key], 'Process')
        }
    }
}

function Get-Setting([string]$Name, [string]$Default) {
    $value = [Environment]::GetEnvironmentVariable($Name, 'Process')
    if (-not [string]::IsNullOrEmpty($value)) { return $value }
    if ($script:DotEnv.ContainsKey($Name)) {
        $value = [string]$script:DotEnv[$Name]
        if (-not [string]::IsNullOrEmpty($value)) { return $value }
    }
    return $Default
}

function New-HexSecret([int]$ByteCount) {
    $bytes = New-Object byte[] $ByteCount
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try {
        $rng.GetBytes($bytes)
    } finally {
        $rng.Dispose()
    }
    $sb = New-Object System.Text.StringBuilder
    foreach ($b in $bytes) {
        [void]$sb.Append($b.ToString('x2'))
    }
    return $sb.ToString()
}

function Test-MfaKey([string]$Value) {
    if ([string]::IsNullOrEmpty($Value)) { return $false }
    return ($Value -match '^[0-9a-fA-F]{64}$')
}

function Test-EnvValue([hashtable]$Map, [string]$Key) {
    if (-not $Map.ContainsKey($Key)) { return $false }
    return -not [string]::IsNullOrEmpty([string]$Map[$Key])
}

function Get-PostgresBin {
    $candidates = New-Object System.Collections.ArrayList
    if (-not [string]::IsNullOrEmpty($env:DCMS_PG_BIN)) {
        [void]$candidates.Add($env:DCMS_PG_BIN)
    }
    [void]$candidates.Add('C:\Program Files\PostgreSQL\18\bin')
    $root = 'C:\Program Files\PostgreSQL'
    if (Test-Path -LiteralPath $root -PathType Container) {
        $dirs = Get-ChildItem -LiteralPath $root -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending
        foreach ($d in $dirs) {
            [void]$candidates.Add((Join-Path $d.FullName 'bin'))
        }
    }
    $initdb = Get-CommandPath 'initdb'
    if ($null -ne $initdb) {
        [void]$candidates.Add((Split-Path -Parent $initdb))
    }
    foreach ($c in $candidates) {
        if ([string]::IsNullOrWhiteSpace($c)) { continue }
        if (Test-Path -LiteralPath (Join-Path $c 'initdb.exe') -PathType Leaf) { return $c }
    }
    return $null
}

function Get-DbConfig {
    $url = Get-Setting 'DCMS_DATABASE_URL' ''
    $uri = $null
    if (-not [string]::IsNullOrEmpty($url) -and $url -match '^postgres(ql)?://') {
        try { $uri = [System.Uri]$url } catch { $uri = $null }
    }

    $hostValue = Get-Setting 'DCMS_DB_HOST' ''
    if ([string]::IsNullOrEmpty($hostValue) -and $null -ne $uri) { $hostValue = $uri.Host }
    if ([string]::IsNullOrEmpty($hostValue)) { $hostValue = '127.0.0.1' }

    $portText = Get-Setting 'DCMS_DB_PORT' ''
    if ([string]::IsNullOrEmpty($portText) -and $null -ne $uri -and $uri.Port -gt 0) {
        $portText = [string]$uri.Port
    }
    if ([string]::IsNullOrEmpty($portText)) { $portText = '55432' }
    $portValue = 55432
    if (-not [int]::TryParse($portText, [ref]$portValue)) {
        throw "DCMS_DB_PORT must be a number, got '$portText'."
    }

    $userValue = Get-Setting 'DCMS_DB_USER' ''
    if ([string]::IsNullOrEmpty($userValue) -and $null -ne $uri) {
        $info = $uri.UserInfo
        $colon = $info.IndexOf(':')
        if ($colon -ge 0) { $userValue = $info.Substring(0, $colon) } else { $userValue = $info }
    }
    if ([string]::IsNullOrEmpty($userValue)) { $userValue = 'dcms' }

    $password = Get-Setting 'DCMS_DB_PASSWORD' ''
    if ([string]::IsNullOrEmpty($password) -and $null -ne $uri) {
        $info = $uri.UserInfo
        $colon = $info.IndexOf(':')
        if ($colon -ge 0 -and $colon -lt ($info.Length - 1)) {
            $password = [Uri]::UnescapeDataString($info.Substring($colon + 1))
        }
    }

    $nameValue = Get-Setting 'DCMS_DB_NAME' ''
    if ([string]::IsNullOrEmpty($nameValue) -and $null -ne $uri) {
        $nameValue = $uri.AbsolutePath.Trim('/')
    }
    if ([string]::IsNullOrEmpty($nameValue)) { $nameValue = 'dcms' }

    return @{
        Host = $hostValue
        Port = $portValue
        Name = $nameValue
        User = $userValue
        Password = $password
        Url = $url
    }
}

function Build-DatabaseUrl([hashtable]$Db) {
    $escaped = [Uri]::EscapeDataString($Db.Password)
    return "postgresql://$($Db.User):$escaped@$($Db.Host):$($Db.Port)/$($Db.Name)"
}

function Write-EnvFile([string[]]$Lines) {
    $encoding = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($script:EnvFile, (($Lines -join "`r`n") + "`r`n"), $encoding)
}

function Add-EnvLines([string[]]$Lines) {
    $encoding = New-Object System.Text.UTF8Encoding($false)
    $existing = ''
    if (Test-Path -LiteralPath $script:EnvFile -PathType Leaf) {
        $existing = [System.IO.File]::ReadAllText($script:EnvFile)
    }
    $prefix = ''
    if ($existing.Length -gt 0 -and -not $existing.EndsWith("`n")) { $prefix = "`r`n" }
    $addition = ($Lines -join "`r`n") + "`r`n"
    [System.IO.File]::AppendAllText($script:EnvFile, ($prefix + $addition), $encoding)
}

function Initialize-EnvFile {
    $exists = Test-Path -LiteralPath $script:EnvFile -PathType Leaf
    if (-not $exists) {
        $password = Get-Setting 'DCMS_DB_PASSWORD' ''
        if ($password -eq 'replace-with-local-db-password') { $password = '' }
        if ([string]::IsNullOrEmpty($password)) { $password = New-HexSecret 24 }
        $mfa = Get-Setting 'DCMS_MFA_KEY' ''
        if ($mfa -eq 'replace-with-64-hexadecimal-characters') { $mfa = '' }
        if ([string]::IsNullOrEmpty($mfa)) { $mfa = New-HexSecret 32 }
        if (-not (Test-MfaKey $mfa)) {
            throw "DCMS_MFA_KEY must be 64 hexadecimal characters. Replace the placeholder before creating .env."
        }
        $hostValue = Get-Setting 'DCMS_DB_HOST' '127.0.0.1'
        $portValue = Get-Setting 'DCMS_DB_PORT' '55432'
        $nameValue = Get-Setting 'DCMS_DB_NAME' 'dcms'
        $userValue = Get-Setting 'DCMS_DB_USER' 'dcms'
        $url = Get-Setting 'DCMS_DATABASE_URL' ''
        if ([string]::IsNullOrEmpty($url)) {
            $db = @{ Host = $hostValue; Port = [int]$portValue; Name = $nameValue; User = $userValue; Password = $password; Url = '' }
            $url = Build-DatabaseUrl $db
        }
        $lines = @(
            '# Generated by dcms.ps1. Do not commit this file.',
            'DCMS_ENV=development',
            "DCMS_DB_HOST=$hostValue",
            "DCMS_DB_PORT=$portValue",
            "DCMS_DB_NAME=$nameValue",
            "DCMS_DB_USER=$userValue",
            "DCMS_DB_PASSWORD=$password",
            "DCMS_DATABASE_URL=$url",
            'DCMS_LISTEN_ADDRESS=127.0.0.1',
            'DCMS_LISTEN_PORT=8080',
            "DCMS_MFA_KEY=$mfa",
            'DCMS_SESSION_TTL_HOURS=12'
        )
        Write-EnvFile $lines
        $script:DotEnv = Read-DotEnvFile $script:EnvFile
        Import-DotEnvToProcess -Force
        Write-Ok 'Created .env with generated local database password and MFA key.'
        return
    }

    $map = Read-DotEnvFile $script:EnvFile
    $missing = New-Object System.Collections.ArrayList
    $password = ''
    if (Test-EnvValue $map 'DCMS_DB_PASSWORD') { $password = [string]$map['DCMS_DB_PASSWORD'] }
    if ([string]::IsNullOrEmpty($password)) { $password = Get-Setting 'DCMS_DB_PASSWORD' '' }
    if ([string]::IsNullOrEmpty($password)) { $password = (Get-DbConfig).Password }

    $clusterExists = Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf
    $placeholderPassword = 'replace-with-local-db-password'
    $passwordIsPlaceholder = $false
    if ($password -eq $placeholderPassword -and -not $clusterExists) {
        $password = ''
        $passwordIsPlaceholder = $true
    }
    $urlIsPlaceholder = $false
    if (Test-EnvValue $map 'DCMS_DATABASE_URL') {
        $existingUrl = [string]$map['DCMS_DATABASE_URL']
        if ($existingUrl -match 'replace-with' -and -not $clusterExists) { $urlIsPlaceholder = $true }
    }

    if ([string]::IsNullOrEmpty($password)) {
        if ($clusterExists) {
            throw "The local cluster exists but DCMS_DB_PASSWORD is missing from .env. Restore the original password or run .\dcms.ps1 db:reset -Force."
        }
        $password = New-HexSecret 24
    }
    if (-not (Test-EnvValue $map 'DCMS_DB_PASSWORD') -or $passwordIsPlaceholder) {
        [void]$missing.Add("DCMS_DB_PASSWORD=$password")
    }

    if (-not (Test-EnvValue $map 'DCMS_ENV')) { [void]$missing.Add('DCMS_ENV=development') }
    if (-not (Test-EnvValue $map 'DCMS_DB_HOST')) { [void]$missing.Add("DCMS_DB_HOST=$(Get-Setting 'DCMS_DB_HOST' '127.0.0.1')") }
    if (-not (Test-EnvValue $map 'DCMS_DB_PORT')) { [void]$missing.Add("DCMS_DB_PORT=$(Get-Setting 'DCMS_DB_PORT' '55432')") }
    if (-not (Test-EnvValue $map 'DCMS_DB_NAME')) { [void]$missing.Add("DCMS_DB_NAME=$(Get-Setting 'DCMS_DB_NAME' 'dcms')") }
    if (-not (Test-EnvValue $map 'DCMS_DB_USER')) { [void]$missing.Add("DCMS_DB_USER=$(Get-Setting 'DCMS_DB_USER' 'dcms')") }
    if (-not (Test-EnvValue $map 'DCMS_DATABASE_URL') -or $urlIsPlaceholder) {
        $db = @{
            Host = Get-Setting 'DCMS_DB_HOST' '127.0.0.1'
            Port = [int](Get-Setting 'DCMS_DB_PORT' '55432')
            Name = Get-Setting 'DCMS_DB_NAME' 'dcms'
            User = Get-Setting 'DCMS_DB_USER' 'dcms'
            Password = $password
            Url = ''
        }
        [void]$missing.Add("DCMS_DATABASE_URL=$(Build-DatabaseUrl $db)")
    }
    if (-not (Test-EnvValue $map 'DCMS_LISTEN_ADDRESS')) { [void]$missing.Add('DCMS_LISTEN_ADDRESS=127.0.0.1') }
    if (-not (Test-EnvValue $map 'DCMS_LISTEN_PORT')) { [void]$missing.Add('DCMS_LISTEN_PORT=8080') }
    if (-not (Test-EnvValue $map 'DCMS_SESSION_TTL_HOURS')) { [void]$missing.Add('DCMS_SESSION_TTL_HOURS=12') }

    $mfa = ''
    if (Test-EnvValue $map 'DCMS_MFA_KEY') { $mfa = [string]$map['DCMS_MFA_KEY'] }
    if ([string]::IsNullOrEmpty($mfa)) {
        $mfa = Get-Setting 'DCMS_MFA_KEY' ''
    }
    if ($mfa -eq 'replace-with-64-hexadecimal-characters') { $mfa = '' }
    if ([string]::IsNullOrEmpty($mfa)) {
        $mfa = New-HexSecret 32
        [void]$missing.Add("DCMS_MFA_KEY=$mfa")
    } elseif (-not (Test-MfaKey $mfa)) {
        throw 'DCMS_MFA_KEY exists but is not 64 hexadecimal characters. Replace it manually; this script will not overwrite an existing secret.'
    }

    if ($missing.Count -gt 0) {
        $toAdd = New-Object System.Collections.ArrayList
        [void]$toAdd.Add('# Added by dcms.ps1')
        foreach ($line in $missing) { [void]$toAdd.Add([string]$line) }
        Add-EnvLines ([string[]]$toAdd.ToArray())
        $script:DotEnv = Read-DotEnvFile $script:EnvFile
        Import-DotEnvToProcess -Force
        Write-Ok "Updated .env with $($missing.Count) missing value(s)."
    }
}

function Ensure-LocalDirectory {
    if (-not (Test-Path -LiteralPath $script:LocalDir -PathType Container)) {
        [void][System.IO.Directory]::CreateDirectory($script:LocalDir)
    }
}

function Test-PostgresRunning([string]$PgBin) {
    if ([string]::IsNullOrEmpty($PgBin)) { return $false }
    if (-not (Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf)) { return $false }
    $pgCtl = Join-Path $PgBin 'pg_ctl.exe'
    if (-not (Test-Path -LiteralPath $pgCtl -PathType Leaf)) { return $false }
    & $pgCtl '-D' $script:PgData 'status' *> $null
    return ($LASTEXITCODE -eq 0)
}

function Test-TcpPort([string]$TargetHost, [int]$Port, [int]$TimeoutMs) {
    $client = New-Object System.Net.Sockets.TcpClient
    try {
        $task = $client.ConnectAsync($TargetHost, $Port)
        if ($task.Wait($TimeoutMs)) { return $client.Connected }
        return $false
    } catch {
        return $false
    } finally {
        $client.Close()
    }
}

function Start-LocalPostgres([string]$PgBin) {
    Ensure-LocalDirectory
    $db = Get-DbConfig
    if (Test-PostgresRunning $PgBin) {
        Write-Info "PostgreSQL already running on $($db.Host):$($db.Port)."
        return
    }
    if (Test-TcpPort $db.Host $db.Port 500) {
        throw "Port $($db.Port) is already in use by another process. Stop it or change DCMS_DB_PORT in .env."
    }
    $pgCtl = Join-Path $PgBin 'pg_ctl.exe'
    $arguments = @(
        '-D', $script:PgData,
        '-l', $script:PgLog,
        '-o', "-p $($db.Port) -h $($db.Host)",
        '-w', 'start'
    )
    Write-Step "Starting local PostgreSQL on $($db.Host):$($db.Port)"
    & $pgCtl @arguments
    if ($LASTEXITCODE -ne 0) {
        $tail = ''
        if (Test-Path -LiteralPath $script:PgLog -PathType Leaf) {
            $tail = (Get-Content -LiteralPath $script:PgLog -Tail 20 -ErrorAction SilentlyContinue) -join [Environment]::NewLine
        }
        throw "pg_ctl start failed. Inspect $($script:PgLog).`n$tail"
    }
    Write-Ok 'Local PostgreSQL started.'
}

function New-LocalCluster([string]$PgBin) {
    Ensure-LocalDirectory
    $db = Get-DbConfig
    if ([string]::IsNullOrEmpty($db.Password)) {
        throw 'DCMS_DB_PASSWORD is empty. Run .\dcms.ps1 setup to generate local credentials.'
    }
    if (Test-Path -LiteralPath $script:PgData) {
        if (Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf) { return }
        throw "$($script:PgData) exists but is not a PostgreSQL cluster. Move or remove it manually, then rerun."
    }
    $pwFile = Join-Path $script:LocalDir ('.pgpw-' + [Guid]::NewGuid().ToString('N') + '.tmp')
    $initdb = Join-Path $PgBin 'initdb.exe'
    try {
        $encoding = New-Object System.Text.UTF8Encoding($false)
        [System.IO.File]::WriteAllText($pwFile, $db.Password + "`n", $encoding)
        Write-Step 'Initializing local PostgreSQL cluster under .local/pgdata'
        & $initdb '-D' $script:PgData '-U' $db.User '--pwfile' $pwFile '--auth' 'scram-sha-256' '--encoding' 'UTF8' '--no-locale'
        if ($LASTEXITCODE -ne 0) {
            throw "initdb failed with exit code $LASTEXITCODE. Remove the partially created .local/pgdata only after inspecting the error."
        }
    } finally {
        if (Test-Path -LiteralPath $pwFile) { Remove-Item -LiteralPath $pwFile -Force }
    }
    Write-Ok 'Local PostgreSQL cluster initialized.'
}

function Invoke-PsqlLocal {
    param(
        [Parameter(Mandatory = $true)][string]$Database,
        [Parameter(Mandatory = $true)][string]$Sql,
        [switch]$File
    )
    $db = Get-DbConfig
    $psql = Join-Path $script:PsqlBin 'psql.exe'
    $oldPassword = $env:PGPASSWORD
    $env:PGPASSWORD = $db.Password
    try {
        $common = @('-X', '-q', '-w', '-v', 'ON_ERROR_STOP=1', '-h', $db.Host, '-p', [string]$db.Port, '-U', $db.User, '-d', $Database)
        if ($File) {
            & $psql @common '-f' $Sql
            $code = $LASTEXITCODE
            if ($code -ne 0) { throw "psql failed applying $Sql (exit $code)." }
            return
        }
        $output = @(& $psql @common '-tA' '-c' $Sql 2>&1)
        $code = $LASTEXITCODE
        if ($code -ne 0) {
            throw "psql failed (exit $code): $($output -join [Environment]::NewLine)"
        }
        return (($output -join "`n").Trim())
    } finally {
        $env:PGPASSWORD = $oldPassword
    }
}

function Invoke-PsqlUrl {
    param(
        [Parameter(Mandatory = $true)][string]$Url,
        [Parameter(Mandatory = $true)][string]$Sql,
        [switch]$File
    )
    $psql = Join-Path $script:PsqlBin 'psql.exe'
    $common = @('-X', '-q', '-w', '-v', 'ON_ERROR_STOP=1', '--dbname', $Url)
    if ($File) {
        & $psql @common '-f' $Sql
        if ($LASTEXITCODE -ne 0) { throw "psql failed applying $Sql (exit $LASTEXITCODE)." }
        return
    }
    $output = @(& $psql @common '-tA' '-c' $Sql 2>&1)
    $code = $LASTEXITCODE
    if ($code -ne 0) {
        throw "psql failed (exit $code): $($output -join [Environment]::NewLine)"
    }
    return (($output -join "`n").Trim())
}

function Get-MigrationFiles {
    $dir = Join-Path $script:RepoRoot 'database\migrations'
    if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
        throw "Migration directory not found: $dir"
    }
    $files = Get-ChildItem -LiteralPath $dir -Filter '*.sql' -File | Sort-Object Name
    if ($files.Count -eq 0) { throw "No .sql migrations found in $dir" }
    return $files
}

function Test-MigrationApplied {
    param(
        [string]$Url,
        [string]$FileName
    )
    $base = [System.IO.Path]::GetFileNameWithoutExtension($FileName)
    $prefix = ($base -split '_')[0]
    $candidates = @($FileName, $base, $prefix)
    $quoted = @()
    foreach ($c in $candidates) {
        if ([string]::IsNullOrEmpty($c)) { continue }
        $quoted += "'" + $c.Replace("'", "''") + "'"
    }
    $inList = $quoted -join ', '
    if ([string]::IsNullOrEmpty($Url)) {
        $hasTable = Invoke-PsqlLocal -Database (Get-DbConfig).Name -Sql "SELECT to_regclass('public.schema_migrations') IS NOT NULL;"
        if ($hasTable -notmatch '^(t|true)$') { return $false }
        $hasVersion = Invoke-PsqlLocal -Database (Get-DbConfig).Name -Sql "SELECT EXISTS (SELECT 1 FROM information_schema.columns WHERE table_schema = 'public' AND table_name = 'schema_migrations' AND column_name = 'version');"
        if ($hasVersion -notmatch '^(t|true)$') {
            throw 'schema_migrations exists but has no version column; refusing to guess which migrations were applied.'
        }
        $result = Invoke-PsqlLocal -Database (Get-DbConfig).Name -Sql "SELECT 1 FROM schema_migrations WHERE version IN ($inList) LIMIT 1;"
    } else {
        $hasTable = Invoke-PsqlUrl -Url $Url -Sql "SELECT to_regclass('public.schema_migrations') IS NOT NULL;"
        if ($hasTable -notmatch '^(t|true)$') { return $false }
        $hasVersion = Invoke-PsqlUrl -Url $Url -Sql "SELECT EXISTS (SELECT 1 FROM information_schema.columns WHERE table_schema = 'public' AND table_name = 'schema_migrations' AND column_name = 'version');"
        if ($hasVersion -notmatch '^(t|true)$') {
            throw 'schema_migrations exists but has no version column; refusing to guess which migrations were applied.'
        }
        $result = Invoke-PsqlUrl -Url $Url -Sql "SELECT 1 FROM schema_migrations WHERE version IN ($inList) LIMIT 1;"
    }
    return ($result -match '^1')
}

function Invoke-MigrateDatabase([string]$Url) {
    $files = Get-MigrationFiles
    foreach ($file in $files) {
        if (Test-MigrationApplied -Url $Url -FileName $file.Name) {
            Write-Info "skip $($file.Name) (already recorded)"
            continue
        }
        Write-Step "Applying $($file.Name)"
        if ([string]::IsNullOrEmpty($Url)) {
            Invoke-PsqlLocal -Database (Get-DbConfig).Name -Sql $file.FullName -File
        } else {
            Invoke-PsqlUrl -Url $Url -Sql $file.FullName -File
        }
        if (-not (Test-MigrationApplied -Url $Url -FileName $file.Name)) {
            Write-Warn "$($file.Name) did not record itself in schema_migrations; it may run again on the next migrate."
        }
    }
    Write-Ok 'Migrations complete.'
}

function Invoke-DbInit {
    $pgBin = Get-PostgresBin
    if ($null -eq $pgBin) {
        throw 'PostgreSQL tools (initdb, pg_ctl, psql) were not found. Install PostgreSQL 18 or set DCMS_PG_BIN to its bin directory.'
    }
    $script:PgBin = $pgBin
    $script:PsqlBin = $pgBin
    Add-ProcessPath $pgBin
    Initialize-EnvFile
    $script:DotEnv = Read-DotEnvFile $script:EnvFile
    Import-DotEnvToProcess
    New-LocalCluster $pgBin
    Start-LocalPostgres $pgBin
    $db = Get-DbConfig
    Write-Step "Ensuring database '$($db.Name)' exists"
    $exists = Invoke-PsqlLocal -Database 'postgres' -Sql "SELECT 1 FROM pg_database WHERE datname = '$($db.Name)';"
    if ($exists -notmatch '^1$') {
        Invoke-PsqlLocal -Database 'postgres' -Sql "CREATE DATABASE `"$($db.Name)`" OWNER `"$($db.User)`";"
        Write-Ok "Created database $($db.Name)."
    } else {
        Write-Ok "Database $($db.Name) already exists."
    }
    Write-Ok "Local database ready at $($db.Host):$($db.Port)."
    Write-Info 'Next: .\dcms.ps1 db:migrate'
}

function Invoke-DbMigrate {
    $pgBin = Get-PostgresBin
    $db = Get-DbConfig
    $hasLocalCluster = Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf
    if ($null -ne $pgBin) {
        $script:PgBin = $pgBin
        $script:PsqlBin = $pgBin
        Add-ProcessPath $pgBin
    }
    if ($hasLocalCluster) {
        if ($null -eq $pgBin) {
            throw 'The local cluster exists but PostgreSQL tools are missing. Set DCMS_PG_BIN to the PostgreSQL bin directory.'
        }
        Initialize-EnvFile
        $script:DotEnv = Read-DotEnvFile $script:EnvFile
        Import-DotEnvToProcess
        Start-LocalPostgres $pgBin
        Invoke-MigrateDatabase ''
        return
    }
    if (-not [string]::IsNullOrEmpty($db.Url) -and $db.Url -notmatch '127\.0\.0\.1:55432') {
        if ($null -eq $pgBin) {
            throw 'psql was not found. Install PostgreSQL client tools or set DCMS_PG_BIN.'
        }
        Write-Info 'No local cluster found; applying migrations to DCMS_DATABASE_URL.'
        Invoke-MigrateDatabase $db.Url
        return
    }
    throw 'Local database is not initialized. Run .\dcms.ps1 db:init first.'
}

function Find-ServerBinary {
    $names = @('dcms-server.exe', 'dcms-server')
    $dirs = @(
        (Join-Path $script:RepoRoot '.build\dev'),
        (Join-Path $script:RepoRoot '.build\release')
    )
    foreach ($dir in $dirs) {
        foreach ($name in $names) {
            $candidate = Join-Path $dir $name
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }
    return $null
}

function Invoke-DbSeed {
    $binary = Find-ServerBinary
    if ($null -eq $binary) {
        throw 'No dcms-server binary found. Build it with .\dcms.ps1 build, then rerun db:seed.'
    }
    if (-not (Test-Path -LiteralPath $script:EnvFile -PathType Leaf)) {
        throw 'No .env found. Run .\dcms.ps1 setup first so the server receives database credentials.'
    }
    Write-Step "Seeding development data with $binary --seed-dev"
    & $binary '--seed-dev'
    if ($LASTEXITCODE -ne 0) {
        throw "dcms-server --seed-dev failed with exit code $LASTEXITCODE."
    }
    Write-Ok 'Development seed completed.'
}

function Invoke-DbReset {
    $forceGiven = [bool]$Force
    foreach ($a in $Arguments) {
        if ($a -eq '--force' -or $a -eq '-Force') { $forceGiven = $true }
    }
    if (-not $forceGiven) {
        throw 'db:reset deletes the local DCMS database. Rerun with explicit confirmation: .\dcms.ps1 db:reset -Force'
    }
    $pgBin = Get-PostgresBin
    if ($null -eq $pgBin) {
        throw 'PostgreSQL tools were not found. Install PostgreSQL 18 or set DCMS_PG_BIN.'
    }
    $script:PgBin = $pgBin
    $script:PsqlBin = $pgBin
    Add-ProcessPath $pgBin
    if (-not (Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf)) {
        Write-Warn 'No local cluster found; creating a fresh one.'
        Invoke-DbInit
        Invoke-DbMigrate
        return
    }
    Initialize-EnvFile
    $script:DotEnv = Read-DotEnvFile $script:EnvFile
    Import-DotEnvToProcess
    Start-LocalPostgres $pgBin
    $db = Get-DbConfig
    Write-Warn "Dropping database '$($db.Name)' and all local data."
    Invoke-PsqlLocal -Database 'postgres' -Sql "SELECT pg_terminate_backend(pid) FROM pg_stat_activity WHERE datname = '$($db.Name)' AND pid <> pg_backend_pid();" | Out-Null
    Invoke-PsqlLocal -Database 'postgres' -Sql "DROP DATABASE IF EXISTS `"$($db.Name)`";" | Out-Null
    Invoke-PsqlLocal -Database 'postgres' -Sql "CREATE DATABASE `"$($db.Name)`" OWNER `"$($db.User)`";" | Out-Null
    Write-Ok "Recreated empty database $($db.Name)."
    Invoke-DbMigrate
}

function Invoke-Configure {
    $cmake = Require-Tool 'cmake' 'Install CMake 3.24+ and add it to PATH.'
    $ninja = Require-Tool 'ninja' 'Install Ninja (MSYS2 UCRT64: pacman -S mingw-w64-ucrt-x86_64-ninja) and add it to PATH.'
    $gxx = Require-Tool 'g++' 'Install MSYS2 UCRT64 GCC and add C:\msys64\ucrt64\bin to PATH for this shell.'
    $gcc = Require-Tool 'gcc' 'Install MSYS2 UCRT64 GCC and add C:\msys64\ucrt64\bin to PATH for this shell.'
    $null = $ninja
    $null = $gxx
    $null = $gcc
    $preset = 'dev'
    if ($script:UseRelease) { $preset = 'release' }
    Write-Step "Configuring CMake preset '$preset'"
    & $cmake '--preset' $preset '-DCMAKE_C_COMPILER=gcc' '-DCMAKE_CXX_COMPILER=g++'
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed (exit $LASTEXITCODE). Missing Drogon is fetched from GitHub; check network and dependencies."
    }
    Write-Ok "CMake configured (.build\$preset)."
}

function Get-BuildPreset {
    if ($script:UseRelease) { return 'release' }
    return 'dev'
}

function Invoke-Build {
    $preset = Get-BuildPreset
    $cache = Join-Path $script:RepoRoot ('.build\' + $preset + '\CMakeCache.txt')
    if (-not (Test-Path -LiteralPath $cache -PathType Leaf)) { Invoke-Configure }
    $cmake = Require-Tool 'cmake' 'Install CMake 3.24+ and add it to PATH.'
    Write-Step "Building preset '$preset'"
    & $cmake '--build' '--preset' $preset
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed (exit $LASTEXITCODE). Inspect the compiler output above."
    }
    $frontend = Find-FrontendPackage
    if ($null -ne $frontend -and ($frontend.Scripts -contains 'build')) {
        Invoke-FrontendScript 'build' $true
    }
    Write-Ok "Build complete (.build\$preset)."
}

function Invoke-Test {
    $preset = Get-BuildPreset
    $cache = Join-Path $script:RepoRoot ('.build\' + $preset + '\CMakeCache.txt')
    if (-not (Test-Path -LiteralPath $cache -PathType Leaf)) {
        throw "No build found for preset '$preset'. Run .\dcms.ps1 build first."
    }
    $ctest = Require-Tool 'ctest' 'Install CMake/CTest and add it to PATH.'
    Write-Step "Running tests for preset '$preset'"
    if ($preset -eq 'dev') {
        & $ctest '--preset' 'dev' '--output-on-failure'
    } else {
        & $ctest '--test-dir' (Join-Path $script:RepoRoot '.build\release') '--output-on-failure'
    }
    if ($LASTEXITCODE -ne 0) {
        throw "Tests failed (exit $LASTEXITCODE)."
    }
    Write-Ok 'Tests passed.'
}

function Invoke-TestSecurity {
    Invoke-Test
    $scanner = Join-Path $script:RepoRoot 'scripts\secret-scan.ps1'
    if (Test-Path -LiteralPath $scanner -PathType Leaf) {
        Write-Step 'Scanning tracked source for obvious secrets'
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $scanner
        if ($LASTEXITCODE -ne 0) {
            throw "Secret scan failed (exit $LASTEXITCODE)."
        }
    } else {
        Write-Warn "Secret scan helper missing: $scanner"
    }
    Write-Info 'Sanitizer and clang-tidy builds run in .github/workflows/security.yml; they are not available in this local Windows build.'
}

function Invoke-TestBrowser {
    $package = Find-FrontendPackage
    if ($null -eq $package) {
        throw 'No package.json found in the repository root or frontend/. Add the frontend package first.'
    }
    $pkg = Get-Content -LiteralPath $package.Path -Raw | ConvertFrom-Json
    $scriptName = $null
    if ($pkg.PSObject.Properties.Name -contains 'scripts') {
        if ($pkg.scripts.PSObject.Properties.Name -contains 'test:browser') { $scriptName = 'test:browser' }
        elseif ($pkg.scripts.PSObject.Properties.Name -contains 'test:e2e') { $scriptName = 'test:e2e' }
    }
    if ($null -eq $scriptName) {
        throw "No test:browser or test:e2e script in $($package.Path). Add Playwright and a browser test script before using this command."
    }
    Invoke-FrontendScript $scriptName $false
    Write-Ok 'Browser tests completed.'
}

function Invoke-Format {
    $formatter = Get-CommandPath 'clang-format'
    $files = Get-CppSourceFiles
    if ($null -eq $formatter) {
        if ($files.Count -gt 0) {
            throw 'clang-format was not found. Install LLVM (winget install LLVM.LLVM) and rerun.'
        }
    } elseif ($files.Count -gt 0) {
        $style = 'LLVM'
        if (Test-Path -LiteralPath (Join-Path $script:RepoRoot '.clang-format') -PathType Leaf) { $style = 'file' }
        Write-Step "Formatting $($files.Count) C++ source file(s) with clang-format"
        foreach ($file in $files) {
            & $formatter '-i' "--style=$style" $file.FullName
            if ($LASTEXITCODE -ne 0) { throw "clang-format failed for $($file.FullName)." }
        }
        Write-Ok 'C++ formatting complete.'
    }
    $frontend = Find-FrontendPackage
    if ($null -ne $frontend -and ($frontend.Scripts -contains 'format')) {
        Invoke-FrontendScript 'format' $true
    }
}

function Invoke-Lint {
    $failed = $false
    $formatter = Get-CommandPath 'clang-format'
    $files = Get-CppSourceFiles
    if ($files.Count -gt 0) {
        if ($null -eq $formatter) {
            Write-Fail 'clang-format was not found; cannot verify C++ formatting. Install LLVM and rerun.'
            $failed = $true
        } else {
            $style = 'LLVM'
            if (Test-Path -LiteralPath (Join-Path $script:RepoRoot '.clang-format') -PathType Leaf) { $style = 'file' }
            Write-Step "Checking format of $($files.Count) C++ source file(s)"
            foreach ($file in $files) {
                & $formatter '--dry-run' '--Werror' "--style=$style" $file.FullName
                if ($LASTEXITCODE -ne 0) {
                    Write-Fail "Formatting violation: $($file.FullName)"
                    $failed = $true
                }
            }
        }
    }
    $frontend = Find-FrontendPackage
    if ($null -ne $frontend -and ($frontend.Scripts -contains 'lint')) {
        Invoke-FrontendScript 'lint' $false
    }
    $bash = Find-Bash
    if ($null -ne $bash) {
        $shellFiles = @()
        $entry = Join-Path $script:RepoRoot 'dcms'
        if (Test-Path -LiteralPath $entry -PathType Leaf) { $shellFiles += $entry }
        $scriptsDir = Join-Path $script:RepoRoot 'scripts'
        if (Test-Path -LiteralPath $scriptsDir -PathType Container) {
            $shellFiles += @(Get-ChildItem -LiteralPath $scriptsDir -Filter '*.sh' -File | ForEach-Object { $_.FullName })
        }
        if ($shellFiles.Count -gt 0) {
            Write-Step 'Checking POSIX shell syntax with bash -n'
            $bashFiles = @($shellFiles | ForEach-Object { $_.Replace('\', '/') })
            & $bash '-n' @bashFiles
            if ($LASTEXITCODE -ne 0) {
                Write-Fail 'bash -n reported a syntax error.'
                $failed = $true
            }
        }
    }
    if ($failed) { throw 'Lint failed.' }
    Write-Ok 'Lint passed.'
}

function Invoke-Dev {
    if (-not (Test-Path -LiteralPath $script:EnvFile -PathType Leaf)) {
        throw 'No .env found. Run .\dcms.ps1 setup first.'
    }
    $pgBin = Get-PostgresBin
    if ($null -ne $pgBin -and (Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf)) {
        $script:PgBin = $pgBin
        $script:PsqlBin = $pgBin
        Add-ProcessPath $pgBin
        Start-LocalPostgres $pgBin
    } else {
        Write-Warn 'No local PostgreSQL cluster found; assuming an external DCMS_DATABASE_URL.'
    }
    $binary = Find-ServerBinary
    if ($null -eq $binary) {
        throw 'No dcms-server binary found. Run .\dcms.ps1 build first.'
    }
    Ensure-LocalDirectory
    if (-not (Test-Path -LiteralPath $script:LogDir -PathType Container)) {
        [void][System.IO.Directory]::CreateDirectory($script:LogDir)
    }
    $outLog = Join-Path $script:LogDir 'server.out.log'
    $errLog = Join-Path $script:LogDir 'server.err.log'
    Write-Step "Starting dcms-server ($binary)"
    $server = Start-Process -FilePath $binary -WorkingDirectory $script:RepoRoot -NoNewWindow -PassThru -RedirectStandardOutput $outLog -RedirectStandardError $errLog
    Start-Sleep -Milliseconds 700
    if ($server.HasExited) {
        $tail = ''
        if (Test-Path -LiteralPath $errLog -PathType Leaf) {
            $tail = (Get-Content -LiteralPath $errLog -Tail 30 -ErrorAction SilentlyContinue) -join [Environment]::NewLine
        }
        throw "dcms-server exited immediately (exit $($server.ExitCode)).`n$tail"
    }
    Write-Ok "dcms-server listening (logs: $outLog, $errLog)."
    try {
        $frontend = Find-FrontendPackage
        if ($null -ne $frontend -and ($frontend.Scripts -contains 'dev')) {
            Invoke-FrontendScript 'dev' $false
        } else {
            Write-Info 'No frontend dev script found. Press Ctrl+C to stop the server.'
            Wait-Process -Id $server.Id
        }
    } finally {
        if (-not $server.HasExited) {
            Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue
        }
    }
}

function Invoke-Package {
    $script:UseRelease = $true
    Invoke-Configure
    Invoke-Build
    $frontend = Find-FrontendPackage
    if ($null -ne $frontend -and ($frontend.Scripts -contains 'build')) {
        Invoke-FrontendScript 'build' $false
    } elseif ($null -ne $frontend) {
        Write-Warn "No build script in $($frontend.Path); frontend assets are not bundled."
    } else {
        Write-Warn 'No frontend package found; packaging the server only.'
    }
    $stage = Join-Path $script:LocalDir 'package'
    if (Test-Path -LiteralPath $stage) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
    [void][System.IO.Directory]::CreateDirectory($stage)
    $binary = Find-ServerBinary
    if ($null -eq $binary) { throw 'No dcms-server binary found after build.' }
    Copy-Item -LiteralPath $binary -Destination $stage -Force
    $migrations = Join-Path $script:RepoRoot 'database\migrations'
    if (Test-Path -LiteralPath $migrations -PathType Container) {
        $dbStage = Join-Path $stage 'database'
        [void][System.IO.Directory]::CreateDirectory($dbStage)
        Copy-Item -LiteralPath $migrations -Destination $dbStage -Recurse -Force
    }
    $public = Join-Path $script:RepoRoot 'frontend\public'
    if (Test-Path -LiteralPath $public -PathType Container) {
        $publicTarget = Join-Path $stage 'frontend'
        [void][System.IO.Directory]::CreateDirectory($publicTarget)
        Copy-Item -LiteralPath $public -Destination $publicTarget -Recurse -Force
    }
    if (Test-Path -LiteralPath $script:EnvExample -PathType Leaf) {
        Copy-Item -LiteralPath $script:EnvExample -Destination (Join-Path $stage '.env.example') -Force
    }
    Write-Ok "Release artifacts staged in $stage"
    Write-Info 'This is a local staging directory, not a signed production package.'
}

function Invoke-Setup {
    Ensure-LocalDirectory
    $cmake = Require-Tool 'cmake' 'Install CMake 3.24+ and add it to PATH.'
    $null = Require-Tool 'ninja' 'Install Ninja and add it to PATH.'
    $null = Require-Tool 'g++' 'Install MSYS2 UCRT64 GCC and add C:\msys64\ucrt64\bin to PATH for this shell.'
    $null = Require-Tool 'gcc' 'Install MSYS2 UCRT64 GCC and add C:\msys64\ucrt64\bin to PATH for this shell.'
    $null = $cmake
    Initialize-EnvFile
    $script:DotEnv = Read-DotEnvFile $script:EnvFile
    Import-DotEnvToProcess
    $pgBin = Get-PostgresBin
    if ($null -eq $pgBin) {
        Write-Warn 'PostgreSQL tools not found; skipping local database setup. Install PostgreSQL 18 or set DCMS_PG_BIN.'
    } else {
        $script:PgBin = $pgBin
        $script:PsqlBin = $pgBin
        Add-ProcessPath $pgBin
        New-LocalCluster $pgBin
        Start-LocalPostgres $pgBin
        $db = Get-DbConfig
        $exists = Invoke-PsqlLocal -Database 'postgres' -Sql "SELECT 1 FROM pg_database WHERE datname = '$($db.Name)';"
        if ($exists -notmatch '^1$') {
            Invoke-PsqlLocal -Database 'postgres' -Sql "CREATE DATABASE `"$($db.Name)`" OWNER `"$($db.User)`";"
        }
        Invoke-DbMigrate
    }
    Invoke-Configure
    $frontend = Find-FrontendPackage
    if ($null -ne $frontend) {
        $pnpm = Get-CommandPath 'pnpm'
        if ($null -eq $pnpm) {
            Write-Warn 'pnpm not found; skipped frontend install. Enable Corepack (corepack enable) or install pnpm, then run pnpm install.'
        } else {
            Write-Step "Installing frontend dependencies in $($frontend.Dir)"
            $lock = Join-Path $frontend.Dir 'pnpm-lock.yaml'
            Push-Location $frontend.Dir
            try {
                if (Test-Path -LiteralPath $lock -PathType Leaf) {
                    & $pnpm 'install' '--frozen-lockfile'
                } else {
                    & $pnpm 'install'
                }
                if ($LASTEXITCODE -ne 0) { throw "pnpm install failed (exit $LASTEXITCODE)." }
            } finally {
                Pop-Location
            }
            Write-Ok 'Frontend dependencies installed.'
        }
    } else {
        Write-Warn 'No package.json found yet; frontend setup was skipped.'
    }
    Write-Ok 'Setup complete.'
    Write-Info 'Next: .\dcms.ps1 build, then .\dcms.ps1 test'
}

function Add-DoctorResult([string]$Name, [string]$Status, [string]$Detail, [string]$Fix) {
    switch ($Status) {
        'FAIL' {
            $script:DoctorFailures = $script:DoctorFailures + 1
            Write-Host ("[FAIL] {0}: {1}" -f $Name, $Detail) -ForegroundColor Red
        }
        'WARN' {
            $script:DoctorWarnings = $script:DoctorWarnings + 1
            Write-Host ("[WARN] {0}: {1}" -f $Name, $Detail) -ForegroundColor Yellow
        }
        default {
            Write-Host ("[ OK ] {0}: {1}" -f $Name, $Detail) -ForegroundColor Green
        }
    }
    if ($Status -ne 'OK' -and -not [string]::IsNullOrEmpty($Fix)) {
        Write-Host ("       fix: {0}" -f $Fix) -ForegroundColor Gray
    }
}

function Invoke-Doctor {
    $os = [System.Environment]::OSVersion.VersionString
    Add-DoctorResult 'OS' 'OK' "$os ($env:PROCESSOR_ARCHITECTURE)" ''

    $gxx = Get-CommandPath 'g++'
    if ($null -eq $gxx) {
        Add-DoctorResult 'Compiler' 'FAIL' 'g++ not found on PATH' 'Install MSYS2 UCRT64 GCC, then add C:\msys64\ucrt64\bin to PATH for this shell.'
        Add-DoctorResult 'C++17 probe' 'FAIL' 'skipped because g++ is missing' 'Install MSYS2 UCRT64 GCC first.'
    } else {
        $versionLine = ''
        try { $versionLine = ((& $gxx '--version' 2>&1) | Select-Object -First 1) } catch { $versionLine = $_.Exception.Message }
        Add-DoctorResult 'Compiler' 'OK' "$gxx ($versionLine)" ''
        $probeDir = Join-Path ([System.IO.Path]::GetTempPath()) ('dcms-doctor-' + [Guid]::NewGuid().ToString('N'))
        try {
            [void][System.IO.Directory]::CreateDirectory($probeDir)
            $probe = Join-Path $probeDir 'probe.cpp'
            $code = '#include <string>' + "`n" + 'int main() { std::string s = "ok"; return s.size() == 2 ? 0 : 1; }' + "`n"
            $encoding = New-Object System.Text.UTF8Encoding($false)
            [System.IO.File]::WriteAllText($probe, $code, $encoding)
            & $gxx '-std=c++17' '-fsyntax-only' $probe 2>&1 | Out-Null
            if ($LASTEXITCODE -eq 0) {
                Add-DoctorResult 'C++17 probe' 'OK' 'g++ accepts -std=c++17' ''
            } else {
                Add-DoctorResult 'C++17 probe' 'FAIL' "g++ rejected -std=c++17 (exit $LASTEXITCODE)" 'Install a GCC toolchain with C++17 support.'
            }
        } finally {
            Remove-Item -LiteralPath $probeDir -Recurse -Force -ErrorAction SilentlyContinue
        }
    }

    $cmake = Get-CommandPath 'cmake'
    if ($null -eq $cmake) {
        Add-DoctorResult 'CMake' 'FAIL' 'cmake not found on PATH' 'Install CMake 3.24+ and add it to PATH.'
    } else {
        $line = ((& $cmake '--version' 2>&1) | Select-Object -First 1)
        $version = $null
        if ($line -match 'cmake version ([0-9]+\.[0-9]+\.[0-9]+)') { $version = [version]$Matches[1] }
        if ($null -ne $version -and $version -lt [version]'3.24.0') {
            Add-DoctorResult 'CMake' 'FAIL' "$line (3.24+ required)" 'Upgrade CMake to 3.24 or newer.'
        } else {
            Add-DoctorResult 'CMake' 'OK' "$cmake ($line)" ''
        }
    }

    $ninja = Get-CommandPath 'ninja'
    if ($null -eq $ninja) {
        Add-DoctorResult 'Ninja' 'FAIL' 'ninja not found on PATH' 'Install Ninja (MSYS2: pacman -S mingw-w64-ucrt-x86_64-ninja) and add it to PATH.'
    } else {
        $ninjaVersion = ((& $ninja '--version' 2>&1) | Select-Object -First 1)
        Add-DoctorResult 'Ninja' 'OK' "$ninja (version $ninjaVersion)" ''
    }

    $drogonHeader = Join-Path $script:MsysRoot 'include\drogon\drogon.h'
    $drogonInstalled = Test-Path -LiteralPath $drogonHeader -PathType Leaf
    $drogonCached = $false
    foreach ($presetDir in @('.build\dev', '.build\release')) {
        $cache = Join-Path $script:RepoRoot (Join-Path $presetDir 'CMakeCache.txt')
        if (Test-Path -LiteralPath $cache -PathType Leaf) {
            $match = Select-String -LiteralPath $cache -Pattern '^Drogon_DIR:' -ErrorAction SilentlyContinue
            if ($null -ne $match) { $drogonCached = $true }
        }
        if (Test-Path -LiteralPath (Join-Path $script:RepoRoot (Join-Path $presetDir '_deps\drogon-src')) -PathType Container) {
            $drogonCached = $true
        }
    }
    if ($drogonInstalled -or $drogonCached) {
        $detail = 'Drogon headers or build cache found'
        if ($drogonCached -and -not $drogonInstalled) { $detail = 'Drogon available from previous FetchContent build' }
        Add-DoctorResult 'Drogon' 'OK' $detail ''
    } else {
        Add-DoctorResult 'Drogon' 'WARN' 'not installed; CMake will fetch Drogon v1.9.9 from GitHub' 'Allow network/git during configure, or install via vcpkg: vcpkg install drogon[postgresql].'
    }

    $pgBin = Get-PostgresBin
    if ($null -eq $pgBin) {
        Add-DoctorResult 'PostgreSQL' 'FAIL' 'initdb/pg_ctl/psql not found' 'Install PostgreSQL 18 or set DCMS_PG_BIN to its bin directory.'
    } else {
        $psql = Join-Path $pgBin 'psql.exe'
        $postgres = Join-Path $pgBin 'postgres.exe'
        $clientVersion = 'unknown'
        $serverVersion = 'unknown'
        if (Test-Path -LiteralPath $psql -PathType Leaf) { $clientVersion = ((& $psql '--version' 2>&1) | Select-Object -First 1) }
        if (Test-Path -LiteralPath $postgres -PathType Leaf) { $serverVersion = ((& $postgres '--version' 2>&1) | Select-Object -First 1) }
        $running = Test-PostgresRunning $pgBin
        $clusterState = 'not initialized'
        if (Test-Path -LiteralPath (Join-Path $script:PgData 'PG_VERSION') -PathType Leaf) {
            if ($running) { $clusterState = 'cluster running' } else { $clusterState = 'cluster stopped' }
        }
        $pgStatus = 'OK'
        if (-not $running) { $pgStatus = 'WARN' }
        Add-DoctorResult 'PostgreSQL' $pgStatus "$clientVersion; $serverVersion; $clusterState" 'Run .\dcms.ps1 db:init to create and start the project-local cluster.'
    }

    $node = Get-CommandPath 'node'
    if ($null -eq $node) {
        Add-DoctorResult 'Node.js' 'FAIL' 'node not found on PATH' 'Install Node.js 24 and add it to PATH.'
    } else {
        $nodeVersion = ((& $node '--version' 2>&1) | Select-Object -First 1)
        $major = 0
        if ($nodeVersion -match '^v([0-9]+)') { $major = [int]$Matches[1] }
        if ($major -lt 20) {
            Add-DoctorResult 'Node.js' 'FAIL' "$nodeVersion installed (20+ required)" 'Upgrade to Node.js 24.'
        } elseif ($major -lt 24) {
            Add-DoctorResult 'Node.js' 'WARN' "$nodeVersion installed (24 recommended)" 'Upgrade to Node.js 24 for the supported toolchain.'
        } else {
            Add-DoctorResult 'Node.js' 'OK' "$node ($nodeVersion)" ''
        }
    }

    $pnpm = Get-CommandPath 'pnpm'
    if ($null -eq $pnpm) {
        Add-DoctorResult 'pnpm' 'WARN' 'pnpm not found on PATH' 'Enable Corepack (corepack enable) or install pnpm, then rerun.'
    } else {
        $pnpmVersion = ((& $pnpm '--version' 2>&1) | Select-Object -First 1)
        Add-DoctorResult 'pnpm' 'OK' "$pnpm (version $pnpmVersion)" ''
    }

    $frontendPackage = Find-FrontendPackage
    $tsc = Find-NodeModuleBin 'typescript' 'bin\tsc'
    if ($null -eq $frontendPackage) {
        Add-DoctorResult 'TypeScript' 'WARN' 'frontend package not scaffolded yet (no package.json)' 'Add package.json, then run .\dcms.ps1 setup.'
        Add-DoctorResult 'Rollup' 'WARN' 'frontend package not scaffolded yet (no package.json)' 'Add package.json, then run .\dcms.ps1 setup.'
    } elseif ($null -eq $node) {
        Add-DoctorResult 'TypeScript' 'FAIL' 'node is missing; cannot run tsc' 'Install Node.js 24 and add it to PATH.'
        Add-DoctorResult 'Rollup' 'FAIL' 'node is missing; cannot run rollup' 'Install Node.js 24 and add it to PATH.'
    } elseif ($null -eq $tsc) {
        Add-DoctorResult 'TypeScript' 'WARN' 'typescript is not installed in node_modules' 'Run .\dcms.ps1 setup (pnpm install).'
    } else {
        $tsVersion = ((& $node $tsc '--version' 2>&1) | Select-Object -First 1)
        Add-DoctorResult 'TypeScript' 'OK' "$tsVersion" ''
    }
    $rollup = Find-NodeModuleBin 'rollup' 'dist\bin\rollup'
    if ($null -eq $frontendPackage) {
        # Already reported above.
    } elseif ($null -ne $node -and $null -ne $rollup) {
        $rollupVersion = ((& $node $rollup '--version' 2>&1) | Select-Object -First 1)
        Add-DoctorResult 'Rollup' 'OK' "$rollupVersion" ''
    } elseif ($null -ne $node) {
        Add-DoctorResult 'Rollup' 'WARN' 'rollup is not installed in node_modules' 'Run .\dcms.ps1 setup (pnpm install).'
    }

    if ($null -eq $frontendPackage) {
        Add-DoctorResult 'Frontend node_modules' 'WARN' 'not applicable until package.json exists' 'Add the frontend package, then run .\dcms.ps1 setup.'
    } else {
        $modules = Join-Path $frontendPackage.Dir 'node_modules'
        if (Test-Path -LiteralPath $modules -PathType Container) {
            Add-DoctorResult 'Frontend node_modules' 'OK' $modules ''
        } else {
            Add-DoctorResult 'Frontend node_modules' 'WARN' "missing at $modules" 'Run .\dcms.ps1 setup or pnpm install in the package directory.'
        }
    }

    $db = Get-DbConfig
    $dbOk = $false
    $dbDetail = 'not checked'
    if ($null -ne $pgBin) {
        $psql = Join-Path $pgBin 'psql.exe'
        $oldTimeout = $env:PGCONNECT_TIMEOUT
        $env:PGCONNECT_TIMEOUT = '3'
        try {
            if (Test-PostgresRunning $pgBin) {
                $script:PsqlBin = $pgBin
                try {
                    $result = Invoke-PsqlLocal -Database $db.Name -Sql 'SELECT current_database();'
                    if ($result -eq $db.Name) { $dbOk = $true; $dbDetail = "connected to $($db.Host):$($db.Port)/$($db.Name)" }
                } catch {
                    $dbDetail = $_.Exception.Message
                }
            } elseif (-not [string]::IsNullOrEmpty($db.Url) -and $db.Url -notmatch '127\.0\.0\.1:55432') {
                $script:PsqlBin = $pgBin
                try {
                    $result = Invoke-PsqlUrl -Url $db.Url -Sql 'SELECT 1;'
                    if ($result -eq '1') { $dbOk = $true; $dbDetail = 'connected to external DCMS_DATABASE_URL' }
                } catch {
                    $dbDetail = $_.Exception.Message
                }
            } else {
                $dbDetail = 'local cluster is not running'
            }
        } finally {
            $env:PGCONNECT_TIMEOUT = $oldTimeout
        }
    } else {
        $dbDetail = 'PostgreSQL client tools not found'
    }
    if ($dbOk) {
        Add-DoctorResult 'Database connectivity' 'OK' $dbDetail ''
    } else {
        Add-DoctorResult 'Database connectivity' 'FAIL' $dbDetail 'Run .\dcms.ps1 db:init, then .\dcms.ps1 db:migrate.'
    }

    $required = @('DCMS_ENV', 'DCMS_DATABASE_URL', 'DCMS_LISTEN_ADDRESS', 'DCMS_LISTEN_PORT', 'DCMS_MFA_KEY', 'DCMS_SESSION_TTL_HOURS')
    $missing = @()
    foreach ($key in $required) {
        if ([string]::IsNullOrEmpty((Get-Setting $key ''))) { $missing += $key }
    }
    $envExists = Test-Path -LiteralPath $script:EnvFile -PathType Leaf
    if ($missing.Count -gt 0) {
        Add-DoctorResult 'Config' 'FAIL' ("missing: " + ($missing -join ', ')) 'Run .\dcms.ps1 setup (or create .env from .env.example).'
    } elseif (-not $envExists) {
        Add-DoctorResult 'Config' 'WARN' 'required values come from process environment; .env is absent' 'Run .\dcms.ps1 setup to create .env for local development.'
    } else {
        Add-DoctorResult 'Config' 'OK' '.env contains the required runtime settings' ''
    }

    $mfa = Get-Setting 'DCMS_MFA_KEY' ''
    if ([string]::IsNullOrEmpty($mfa)) {
        Add-DoctorResult 'MFA key' 'FAIL' 'DCMS_MFA_KEY is missing' 'Run .\dcms.ps1 setup to generate a 64-hex development key.'
    } elseif (-not (Test-MfaKey $mfa)) {
        Add-DoctorResult 'MFA key' 'FAIL' 'DCMS_MFA_KEY is not 64 hexadecimal characters' 'Replace it with 64 hex characters; do not reuse a production key.'
    } else {
        Add-DoctorResult 'MFA key' 'OK' '64-hex key present (value not displayed)' ''
    }

    $cacheDev = Join-Path $script:RepoRoot '.build\dev\CMakeCache.txt'
    if (Test-Path -LiteralPath $cacheDev -PathType Leaf) {
        Add-DoctorResult 'Build cache' 'OK' '.build/dev is configured' ''
    } else {
        Add-DoctorResult 'Build cache' 'WARN' '.build/dev is not configured' 'Run .\dcms.ps1 configure.'
    }

    Write-Info ''
    if ($script:DoctorFailures -gt 0) {
        Write-Host ("Doctor: {0} blocking issue(s), {1} warning(s)." -f $script:DoctorFailures, $script:DoctorWarnings) -ForegroundColor Red
    } else {
        Write-Host ("Doctor: no blocking issues ({0} warning(s))." -f $script:DoctorWarnings) -ForegroundColor Green
    }
}

function Get-CppSourceFiles {
    $files = @()
    foreach ($dirName in @('server', 'apps', 'tests')) {
        $dir = Join-Path $script:RepoRoot $dirName
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) { continue }
        $files += @(Get-ChildItem -LiteralPath $dir -Recurse -File -ErrorAction SilentlyContinue | Where-Object {
            $_.Extension -in @('.cpp', '.cc', '.cxx', '.h', '.hpp', '.hxx')
        })
    }
    return $files
}

function Find-FrontendPackage {
    foreach ($dir in @($script:RepoRoot, (Join-Path $script:RepoRoot 'frontend'))) {
        $path = Join-Path $dir 'package.json'
        if (Test-Path -LiteralPath $path -PathType Leaf) {
            $manager = 'pnpm'
            if (Test-Path -LiteralPath (Join-Path $dir 'package-lock.json') -PathType Leaf) { $manager = 'npm' }
            if (Test-Path -LiteralPath (Join-Path $dir 'yarn.lock') -PathType Leaf) { $manager = 'yarn' }
            $pkg = Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
            $scripts = @()
            if ($pkg.PSObject.Properties.Name -contains 'scripts') {
                $scripts = @($pkg.scripts.PSObject.Properties.Name)
            }
            return [pscustomobject]@{
                Dir = $dir
                Path = $path
                Manager = $manager
                Package = $pkg
                Scripts = $scripts
            }
        }
    }
    return $null
}

function Get-PackageManager([string]$Directory, [string]$Default) {
    if (Test-Path -LiteralPath (Join-Path $Directory 'pnpm-lock.yaml') -PathType Leaf) { return 'pnpm' }
    if (Test-Path -LiteralPath (Join-Path $Directory 'package-lock.json') -PathType Leaf) { return 'npm' }
    if (Test-Path -LiteralPath (Join-Path $Directory 'yarn.lock') -PathType Leaf) { return 'yarn' }
    return $Default
}

function Invoke-FrontendScript([string]$ScriptName, [bool]$Optional) {
    $frontend = Find-FrontendPackage
    if ($null -eq $frontend) {
        if ($Optional) { return }
        throw 'No package.json found in the repository root or frontend/.'
    }
    if (-not ($frontend.Scripts -contains $ScriptName)) {
        if ($Optional) { return }
        throw "No '$ScriptName' script in $($frontend.Path)."
    }
    $manager = Get-PackageManager $frontend.Dir 'pnpm'
    $exe = Get-CommandPath $manager
    if ($null -eq $exe) {
        throw "$manager was not found. Enable Corepack (corepack enable) or install $manager, then rerun."
    }
    Write-Step "Running $manager run $ScriptName in $($frontend.Dir)"
    Push-Location $frontend.Dir
    try {
        & $exe 'run' $ScriptName
        if ($LASTEXITCODE -ne 0) { throw "$manager run $ScriptName failed (exit $LASTEXITCODE)." }
    } finally {
        Pop-Location
    }
}

function Find-NodeModuleBin([string]$ModuleName, [string]$RelativeBin) {
    foreach ($base in @($script:RepoRoot, (Join-Path $script:RepoRoot 'frontend'))) {
        $candidate = Join-Path $base (Join-Path 'node_modules' (Join-Path $ModuleName $RelativeBin))
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        $candidateCmd = $candidate + '.cmd'
        if (Test-Path -LiteralPath $candidateCmd -PathType Leaf) { return $candidateCmd }
    }
    return $null
}

function Find-Bash {
    if ($env:OS -ne 'Windows_NT') {
        return (Get-CommandPath 'bash')
    }
    foreach ($candidate in @('C:\msys64\usr\bin\bash.exe', 'C:\Program Files\Git\bin\bash.exe', 'C:\Program Files\Git\usr\bin\bash.exe')) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    }
    return $null
}

function Show-Help {
    Write-Host 'DCMS developer operations'
    Write-Host ''
    Write-Host 'Usage: .\dcms.ps1 <command> [options]'
    Write-Host ''
    Write-Host 'Commands:'
    Write-Host '  setup          Create .env, init/start local PostgreSQL, migrate, configure CMake, install frontend deps'
    Write-Host '  doctor         Report toolchain, database, config and frontend readiness with fixes'
    Write-Host '  configure      Configure CMake preset dev (or release with -Release)'
    Write-Host '  build          Build CMake preset dev (or release with -Release)'
    Write-Host '  test           Run CTest for the configured preset'
    Write-Host '  test:security  Run tests plus the secret scan (sanitizers run in CI)'
    Write-Host '  test:browser   Run the frontend browser test script'
    Write-Host '  format         Format C++ and frontend sources'
    Write-Host '  lint           Check C++ formatting, frontend lint and shell syntax'
    Write-Host '  dev            Start local PostgreSQL, dcms-server and the frontend dev server'
    Write-Host '  package        Build release server and stage artifacts under .local/package'
    Write-Host '  db:init        Create/start .local/pgdata and ensure the dcms database'
    Write-Host '  db:migrate     Apply database/migrations/*.sql in lexical order'
    Write-Host '  db:seed        Run dcms-server --seed-dev using the built binary'
    Write-Host '  db:reset       Drop and recreate the local database (requires -Force)'
    Write-Host ''
    Write-Host 'Options:'
    Write-Host '  -Release       Use the release CMake preset for configure/build/test'
    Write-Host '  -Force         Confirm destructive db:reset'
}

# Put expected tool locations on this process PATH only. No machine changes.
Add-ProcessPath $script:MsysRoot
Add-ProcessPath (Join-Path $script:MsysRoot 'bin')
$pgBinForPath = Get-PostgresBin
if ($null -ne $pgBinForPath) { Add-ProcessPath $pgBinForPath }

$script:DotEnv = Read-DotEnvFile $script:EnvFile
Import-DotEnvToProcess

try {
    switch ($Command.ToLowerInvariant()) {
        'setup' { Invoke-Setup }
        'doctor' {
            Invoke-Doctor
            if ($script:DoctorFailures -gt 0) { exit 1 }
        }
        'configure' { Invoke-Configure }
        'build' { Invoke-Build }
        'test' { Invoke-Test }
        'test:security' { Invoke-TestSecurity }
        'test:browser' { Invoke-TestBrowser }
        'format' { Invoke-Format }
        'lint' { Invoke-Lint }
        'dev' { Invoke-Dev }
        'package' { Invoke-Package }
        'db:init' { Invoke-DbInit }
        'db:migrate' { Invoke-DbMigrate }
        'db:seed' { Invoke-DbSeed }
        'db:reset' { Invoke-DbReset }
        'help' { Show-Help }
        '--help' { Show-Help }
        '-h' { Show-Help }
        default {
            Show-Help
            throw "Unknown command '$Command'."
        }
    }
} catch {
    Write-Fail $_.Exception.Message
    exit 1
}
