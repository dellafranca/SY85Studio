# Developer migration only. By default list, do not move. Run in elevated 64-bit
# PowerShell only after saving and closing every DAW and SY85 Studio instance.
[CmdletBinding()]
param([switch]$Backup)
$ErrorActionPreference='Stop'
if(![Environment]::Is64BitProcess){throw 'Use 64-bit PowerShell'}
. (Join-Path $PSScriptRoot 'InstallOwnership.ps1')
function Assert-PlainPath([string]$Path) {
    for($p=$Path;$p;$p=Split-Path -Parent $p){
        if(Test-Path -LiteralPath $p){
            if((Get-Item -LiteralPath $p -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Reparse point: $p"}
        }
        if((Split-Path -Parent $p) -eq $p){break}
    }
}
function Assert-PlainTree([string]$Path) {
    Assert-PlainPath $Path
    if(!(Test-Path -LiteralPath $Path -PathType Container)){throw "Expected complete VST3 directory: $Path"}
    foreach($child in @(Get-ChildItem -LiteralPath $Path -Force)){
        if($child.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Reparse point: $($child.FullName)"}
        if($child.PSIsContainer){Assert-PlainTree $child.FullName}
    }
}
$root=Join-Path ([Environment]::GetFolderPath('CommonProgramFiles')) 'VST3'
$paths=@(@('SY85 Studio.vst3','SY85 Studio Audio.vst3') | ForEach-Object {Join-Path $root $_})
$existing=@($paths | Where-Object {Test-Path -LiteralPath $_})
$owner=Get-SY85InstallOwnership
if($owner.OwnerPresent -or $owner.RegistrationPresent){throw 'Setup owns this installation; use Windows Apps to uninstall it instead.'}
if(!$existing.Count){Write-Host 'No manual SY85 Studio bundles found.';return}
$existing | ForEach-Object {Write-Host "Manual bundle: $_"}
if(!$Backup){Write-Host 'Read-only listing. Add -Backup to move these complete bundles outside the VST3 scan path.';return}
if(Get-Process -Name 'Ableton Live*','SY85 Studio','SY85Bridge' -ErrorAction SilentlyContinue){throw 'Close all DAWs, SY85 Studio and MIDI Setup, then wait for the MIDI helper to exit.'}
foreach($p in $existing){Assert-PlainTree $p}
$backupRoot=Join-Path $env:LOCALAPPDATA 'SY85Studio\VST3-backups'
Assert-PlainPath $backupRoot
$archive=Join-Path $backupRoot ('installer-test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $archive | Out-Null
$moved=@()
try{
    foreach($p in $existing){
        Move-Item -LiteralPath $p -Destination $archive
        $moved+=@($p)
    }
}catch{
    foreach($p in $moved){
        $old=Join-Path $archive (Split-Path $p -Leaf)
        if(!(Test-Path -LiteralPath $p)){Move-Item -LiteralPath $old -Destination $p}
    }
    throw
}
Write-Host "Saved previous complete bundle(s): $archive"
Write-Host 'Keep this backup; user settings and any standalone program folder were not moved.'
