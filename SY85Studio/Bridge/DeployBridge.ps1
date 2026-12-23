# Deployment helpers. Dot-source from Build.ps1; do not kill unrelated processes.
function Test-BridgeUpdateNeeded {
    param([Parameter(Mandatory=$true)][string]$Source,
          [Parameter(Mandatory=$true)][string]$Destination)
    if (!(Test-Path -LiteralPath $Source -PathType Leaf)) {
        throw "Compiled SY85Bridge executable not found: $Source"
    }
    if (!(Test-Path -LiteralPath $Destination -PathType Leaf)) { return $true }
    return ((Get-FileHash -LiteralPath $Source -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash)
}

function Stop-InstalledSY85Bridge {
    param([Parameter(Mandatory=$true)][string]$Destination)
    $installed = [System.IO.Path]::GetFullPath($Destination)
    foreach ($process in @(Get-Process -Name 'SY85Bridge' -ErrorAction SilentlyContinue)) {
        # Do not stop a different copy, nor guess if its path is inaccessible.
        try { $path = $process.Path } catch { continue }
        if (!$path -or ![string]::Equals([System.IO.Path]::GetFullPath($path), $installed,
                [System.StringComparison]::OrdinalIgnoreCase)) { continue }
        Write-Host "Stopping installed SysEx bridge (PID $($process.Id)) for upgrade..."
        try {
            # Prefer a clean shutdown. The hidden helper may have no accessible
            # main window, so a bounded wait followed by termination is needed.
            if (!$process.HasExited) {
                if ($process.CloseMainWindow()) { [void]$process.WaitForExit(2500) }
                if (!$process.HasExited) {
                    Stop-Process -InputObject $process -Force -ErrorAction Stop
                    if (!$process.WaitForExit(5000)) { throw 'Bridge did not exit' }
                }
            }
        } catch {
            # A process can exit between the check and the stop request.
            if (!$process.HasExited) { throw }
        }
    }
}

function Install-SY85Bridge {
    param([Parameter(Mandatory=$true)][string]$Source,
          [Parameter(Mandatory=$true)][string]$Destination)
    if (!(Test-BridgeUpdateNeeded -Source $Source -Destination $Destination)) {
        return
    }
    $dir = Split-Path -Parent $Destination
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    # Stage a validated executable on the same volume BEFORE stopping the helper.
    $token = [guid]::NewGuid().ToString("N")
    $staged = Join-Path $dir ("SY85Bridge-" + $token + ".tmp")
    $backup = Join-Path $dir ("SY85Bridge-" + $token + ".bak")
    try {
        Copy-Item -LiteralPath $Source -Destination $staged -Force -ErrorAction Stop
        $expected = (Get-FileHash -LiteralPath $Source -Algorithm SHA256).Hash
        if ((Get-FileHash -LiteralPath $staged -Algorithm SHA256).Hash -ne $expected) {
            throw 'Staged bridge failed SHA256 verification'
        }
        Stop-InstalledSY85Bridge -Destination $Destination
        if (Test-Path -LiteralPath $Destination -PathType Leaf) {
            # Replace rather than truncating a running/locked executable.
            # Windows preserves the old executable if replacement cannot occur.
            [System.IO.File]::Replace($staged, $Destination, $backup)
        } else {
            [System.IO.File]::Move($staged, $Destination)
        }
        if ((Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash -ne $expected) {
            throw "Installed bridge failed SHA256 verification; prior executable, if any, retained at $backup"
        }
        if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force -ErrorAction SilentlyContinue }
    } finally {
        if (Test-Path -LiteralPath $staged) { Remove-Item -LiteralPath $staged -Force -ErrorAction SilentlyContinue }
    }
}
