# Development checkout only. Never install or replace the stable VST3.
param(
    [string]$JuceDir = "$env:USERPROFILE\OneDrive\Documents\JUCE",
    [string]$AsioSdkDir = "C:\SDKs\asiosdk",
    [switch]$Launch
)
$ErrorActionPreference = 'Stop'
try {
    if (Get-Process -Name 'SY85 Studio' -ErrorAction SilentlyContinue) {
        throw 'Save and close SY85 Studio Standalone before building. It will not be closed automatically.'
    }
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'Build.ps1') -Configuration Release -JuceDir $JuceDir -AsioSdkDir $AsioSdkDir -SkipPackage
    $code = $LASTEXITCODE
    Write-Output "Build exit code: $code"
    if ($code -ne 0) { exit $code }

    $app = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot 'build\SY85Studio_artefacts\Release\Standalone\SY85 Studio.exe')).Path
    $desktop = [Environment]::GetFolderPath('Desktop')
    if (!$desktop -or !(Test-Path -LiteralPath $desktop -PathType Container)) { throw 'Desktop directory not available' }
    $shell = New-Object -ComObject WScript.Shell
    $link = Join-Path $desktop 'SY85 Studio 2.0 Development.lnk'
    $shortcut = $shell.CreateShortcut($link)
    $shortcut.TargetPath = $app
    $shortcut.WorkingDirectory = Split-Path $app
    $shortcut.IconLocation = "$app,0"
    $shortcut.Save()
    Write-Output "Desktop shortcut: $link"
    if ($Launch) { Start-Process -FilePath $app -WorkingDirectory (Split-Path $app) }
    exit 0
} catch {
    Write-Output ($_ | Out-String)
    exit 1
}
