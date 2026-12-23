# Windows-only test: install/update/idempotence in a temporary folder. Does not
# touch %LOCALAPPDATA% or run/stop the user's real helper.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot '..\Bridge\DeployBridge.ps1')
$root=Join-Path ([System.IO.Path]::GetTempPath()) ('SY85DeployTest-' + [guid]::NewGuid().ToString('N'))
function Check($condition, $message) { if (!$condition) { throw $message } }
try {
    New-Item -ItemType Directory -Path $root | Out-Null
    $source=Join-Path $root 'build.exe'
    $dir=Join-Path $root 'install'
    $dst=Join-Path $dir 'SY85Bridge.exe'
    [System.IO.File]::WriteAllText($source, 'v1')
    Check (Test-BridgeUpdateNeeded -Source $source -Destination $dst) 'Missing destination must update'
    Install-SY85Bridge -Source $source -Destination $dst
    Check ([System.IO.File]::ReadAllText($dst) -eq 'v1') 'First installation failed'
    $config=Join-Path $dir 'bridge-ports.txt'
    [System.IO.File]::WriteAllText($config, 'remembered configuration')
    Check (!(Test-BridgeUpdateNeeded -Source $source -Destination $dst)) 'Identical build should be a no-op'
    $lastWrite=(Get-Item -LiteralPath $dst).LastWriteTimeUtc
    Install-SY85Bridge -Source $source -Destination $dst
    Check ((Get-Item -LiteralPath $dst).LastWriteTimeUtc -eq $lastWrite) 'No-op rewrote file'
    [System.IO.File]::WriteAllText($source, 'v2')
    Install-SY85Bridge -Source $source -Destination $dst
    Check ([System.IO.File]::ReadAllText($dst) -eq 'v2') 'Upgrade failed'
    Check ([System.IO.File]::ReadAllText($config) -eq 'remembered configuration') 'Config changed'
    Check (@(Get-ChildItem -LiteralPath $dir -Filter '*.tmp').Count -eq 0) 'Staging files left behind'
    Check (@(Get-ChildItem -LiteralPath $dir -Filter '*.bak').Count -eq 0) 'Backup files left behind after verified upgrade'
    $rejected=$false
    try { Install-SY85Bridge -Source (Join-Path $root 'missing.exe') -Destination $dst } catch { $rejected=$true }
    Check $rejected 'Missing source not rejected'
    Check ([System.IO.File]::ReadAllText($dst) -eq 'v2') 'Missing source damaged installed file'
    Write-Host 'PASS deployment upgrade, no-op, config preservation and missing source rejection'
} finally {
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}
