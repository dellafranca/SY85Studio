# Read-only verification of setup's installed files, or absence after uninstall.
[CmdletBinding()]
param([string]$CandidateDir='', [switch]$Uninstalled)
$ErrorActionPreference='Stop'
if(![Environment]::Is64BitProcess){throw 'Use 64-bit PowerShell'}
. (Join-Path $PSScriptRoot 'InstallOwnership.ps1')
$root=Split-Path -Parent $PSScriptRoot
$cmake=Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if($cmake -notmatch 'project\(SY85Studio VERSION ([0-9]+\.[0-9]+\.[0-9]+)\b'){throw 'Cannot determine release version'}
$version=$Matches[1]
$name="SY85Studio-v$version-win-x64"
if(!$CandidateDir){
    $latest=Get-ChildItem -LiteralPath (Join-Path $root 'dist') -Directory |
        Where-Object {($_.Name -like "$name-*" -or $_.Name -like "SY85Studio-v$version-publication-candidate-*") -and (Test-Path -LiteralPath (Join-Path $_.FullName "$name-setup.exe") -PathType Leaf)} |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if(!$latest){throw 'No matching setup candidate; run Build.ps1 -RequireInstaller first'}
    $CandidateDir=$latest.FullName
}
Write-Host "Checking against: $CandidateDir"
function Get-Sha([string]$Path){(Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()}
function Read-Manifest([string[]]$Lines){
    $map=@{}
    foreach($line in $Lines){
        if($line -notmatch '^([a-fA-F0-9]{64})  (.+)$'){throw "Invalid hash line: $line"}
        $hash=$Matches[1].ToLowerInvariant(); $path=$Matches[2]
        if($map.ContainsKey($path)){throw "Duplicate hash entry: $path"}
        $map[$path]=$hash
    }
    return $map
}
$sums=Read-Manifest (Get-Content -LiteralPath (Join-Path $CandidateDir 'SHA256SUMS.txt'))
$zipName="$name-portable.zip"; $setupName="$name-setup.exe"
$expectedArtifacts=@($zipName,$setupName)
$sourceName="SY85Studio-v$version-source.zip"
if($sums.ContainsKey($sourceName)){$expectedArtifacts+=$sourceName}
if($sums.Count -ne $expectedArtifacts.Count){throw 'Unexpected artifact manifest'}
foreach($f in $expectedArtifacts){
    if(!$sums.ContainsKey($f) -or (Get-Sha (Join-Path $CandidateDir $f)) -ne $sums[$f]){throw "Artifact verification failed: $f"}
}
$app=Join-Path ([Environment]::GetFolderPath('ProgramFiles')) 'SY85 Studio'
$vstRoot=Join-Path ([Environment]::GetFolderPath('CommonProgramFiles')) 'VST3'
$vst=Join-Path $vstRoot 'SY85 Studio.vst3'
$legacy=Join-Path $vstRoot 'SY85 Studio Audio.vst3'
# Exact allowed destination map; never interpret arbitrary ZIP paths.
$paths=@{
 'Standalone/SY85 Studio.exe'=(Join-Path $app 'SY85 Studio.exe')
 'READ-ME.txt'=(Join-Path $app 'READ-ME.txt')
 'PAYLOAD-SHA256.txt'=(Join-Path $app 'PAYLOAD-SHA256.txt')
}
foreach($p in @('QuickStart.txt','UserGuide.md','KnownIssues.md','ThirdPartyNotices.md','ProjectLicense.md','RuntimeDependencies.txt','Licenses/AGPL-3.0.txt','Licenses/GPL-3.0.txt','Licenses/InnoSetup.txt','Licenses/Barlow-OFL.txt','Licenses/DMMono-OFL.txt')){
    $paths["Docs/$p"]=Join-Path $app "Docs/$p"
}
# Explicit, validated notice paths from the matching source release.
. (Join-Path $PSScriptRoot 'DependencyNotices.ps1')
$noticePaths=@(Get-SY85NoticePaths -ProjectRoot (Split-Path -Parent $PSScriptRoot)) + @('Docs/SourceAccess.txt')
foreach($p in $noticePaths){$paths[$p]=Join-Path $app $p}
# The embedded runtime is verified in the ZIP, but setup does not install it into the app.
$zipOnly='Prerequisites/vc_redist.x64.exe'
$prefix='VST3/SY85 Studio.vst3/'
$module=$prefix+'Contents/x86_64-win/SY85 Studio.vst3'
$bridge=$prefix+'Contents/Resources/SY85Bridge.exe'
foreach($p in @('Contents/x86_64-win/SY85 Studio.vst3','Contents/Resources/SY85Bridge.exe','Contents/Resources/moduleinfo.json','Contents/moduleinfo.json','desktop.ini','Plugin.ico')){
    $paths[$prefix+$p]=Join-Path $vst $p
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead((Join-Path $CandidateDir $zipName))
try{
    $entries=@{}
    foreach($e in $archive.Entries){
        $path=$e.FullName.Replace('\','/')
        if((!$paths.ContainsKey($path) -and $path -ne $zipOnly) -or $entries.ContainsKey($path)){throw "Unexpected/duplicate ZIP entry: $path"}
        $entries[$path]=$e
    }
    $required=@('Standalone/SY85 Studio.exe',$module,$bridge,'READ-ME.txt','PAYLOAD-SHA256.txt','Docs/QuickStart.txt','Docs/UserGuide.md','Docs/KnownIssues.md','Docs/ThirdPartyNotices.md','Docs/ProjectLicense.md','Docs/RuntimeDependencies.txt','Docs/Licenses/AGPL-3.0.txt','Docs/Licenses/GPL-3.0.txt','Docs/Licenses/InnoSetup.txt',$zipOnly,'Docs/Licenses/Barlow-OFL.txt','Docs/Licenses/DMMono-OFL.txt')
    $required += $noticePaths
    foreach($p in $required){if(!$entries.ContainsKey($p)){throw "Missing ZIP entry: $p"}}
    $r=[IO.StreamReader]::new($entries['PAYLOAD-SHA256.txt'].Open())
    try{$manifest=Read-Manifest ($r.ReadToEnd().TrimEnd() -split '\r?\n')}finally{$r.Dispose()}
    if($manifest.Count -ne ($entries.Count-1) -or $manifest.ContainsKey('PAYLOAD-SHA256.txt')){throw 'Unexpected manifest entry count'}
    foreach($p in $entries.Keys){
        $s=$entries[$p].Open()
        try{$hash=(Get-FileHash -InputStream $s -Algorithm SHA256).Hash.ToLowerInvariant()}finally{$s.Dispose()}
        if($p -eq 'PAYLOAD-SHA256.txt'){$manifest[$p]=$hash}
        elseif(!$manifest.ContainsKey($p) -or $manifest[$p] -ne $hash){throw "ZIP payload differs: $p"}
        if($p -eq $zipOnly){continue}
        $dest=$paths[$p]
        if($Uninstalled){
            if(Test-Path -LiteralPath $dest){throw "Installed file remains: $dest"}
        }else{
            if(!(Test-Path -LiteralPath $dest -PathType Leaf) -or (Get-Sha $dest) -ne $hash){throw "Installed file differs or is missing: $dest"}
        }
    }
}finally{$archive.Dispose()}
$owner=Get-SY85InstallOwnership
if($Uninstalled){
    if($owner.Values.ContainsKey('Version') -or $owner.RegistrationPresent){throw 'Installer registration remains'}
    Write-Host "PASS: all $($entries.Count-1) installed package files removed; uninstall registration removed."
}else{
    if(!$owner.OwnerPresent -or !$owner.RegistrationPresent -or !$owner.UninstallString){throw 'Installer registration missing'}
    $expected=@{Version="$version.0";AppDir=$app;VstDir=$vst;StandaloneSHA=$manifest['Standalone/SY85 Studio.exe'];VstSHA=$manifest[$module];BridgeSHA=$manifest[$bridge]}
    foreach($k in $expected.Keys){if($owner.Values[$k] -ne $expected[$k]){throw "Installer ownership mismatch: $k"}}
    if(Test-Path -LiteralPath $legacy){throw 'Duplicate legacy VST3 bundle present'}
    Write-Host "PASS: all $($entries.Count-1) installed package files match their verified ZIP; installer registration matches."
}
