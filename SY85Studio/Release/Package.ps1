# Build a local distribution candidate from a successfully tested Release build.
# No upload, installation, automatic download, SDK copy or helper launch.
[CmdletBinding()]
param([string]$IsccPath='', [switch]$SkipInstaller, [switch]$ValidateOnly, [switch]$RequireInstaller)
$ErrorActionPreference='Stop'
if($RequireInstaller -and ($SkipInstaller -or $ValidateOnly)){throw 'Choose -RequireInstaller without -SkipInstaller or -ValidateOnly'}
if($IsccPath -and $SkipInstaller){throw 'Choose either -IsccPath or -SkipInstaller'}
. (Join-Path $PSScriptRoot 'Find-InnoSetup.ps1')
if(!$SkipInstaller -and !$ValidateOnly){$IsccPath=Find-InnoSetup $IsccPath}
if($RequireInstaller -and !$IsccPath){throw 'Inno Setup 6.3+ is required. Install it or pass -IsccPath.'}
$root=Split-Path -Parent $PSScriptRoot
$config='Release'
$build=Join-Path $root 'build'
$cmakeText=Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
if($cmakeText -notmatch 'project\(SY85Studio VERSION ([0-9]+\.[0-9]+\.[0-9]+)\b'){throw 'Cannot determine release version'}
$version=$Matches[1]
$name="SY85Studio-v$version-win-x64"
$bundle=Join-Path $build "SY85StudioFX_artefacts\$config\VST3\SY85 Studio.vst3"
$standalone=Join-Path $build "SY85Studio_artefacts\$config\Standalone\SY85 Studio.exe"
$compiledBridge=Join-Path $build "SY85Bridge_artefacts\$config\SY85Bridge.exe"
$moduleRel='Contents\x86_64-win\SY85 Studio.vst3'
$bridgeRel='Contents\Resources\SY85Bridge.exe'
$module=Join-Path $bundle $moduleRel
$bridge=Join-Path $bundle $bridgeRel

function Get-Sha256([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}
function Assert-X64Pe([string]$Path) {
    if(!(Test-Path -LiteralPath $Path -PathType Leaf)){throw "Missing Release binary: $Path"}
    $stream=[IO.File]::OpenRead($Path)
    $reader=[IO.BinaryReader]::new($stream)
    try{
        if($stream.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5a4d){throw "Not a PE binary: $Path"}
        $stream.Position=0x3c; $pe=$reader.ReadUInt32()
        if($pe -gt ($stream.Length - 26)){throw "Invalid PE header: $Path"}
        $stream.Position=$pe
        if($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x8664){throw "Expected x64 PE: $Path"}
        # Skip remainder of the 20-byte COFF header; verify PE32+ optional header.
        $stream.Position=$pe+24
        if($reader.ReadUInt16() -ne 0x20b){throw "Expected PE32+: $Path"}
    }finally{$reader.Dispose();$stream.Dispose()}
}
function Assert-SetupPe([string]$Path) {
    $stream=[IO.File]::OpenRead($Path)
    $reader=[IO.BinaryReader]::new($stream)
    try{
        if($stream.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5a4d){throw "Not a PE installer: $Path"}
        $stream.Position=0x3c; $pe=$reader.ReadUInt32()
        if($pe -gt ($stream.Length - 26)){throw "Invalid setup PE header: $Path"}
        $stream.Position=$pe
        if($reader.ReadUInt32() -ne 0x4550){throw "Invalid setup signature: $Path"}
        $machine=$reader.ReadUInt16()
        $stream.Position=$pe+24; $magic=$reader.ReadUInt16()
        if(!(($machine -eq 0x14c -and $magic -eq 0x10b) -or ($machine -eq 0x8664 -and $magic -eq 0x20b))){throw 'Unexpected setup executable architecture'}
    }finally{$reader.Dispose();$stream.Dispose()}
    $v=[Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    if("$($v.FileMajorPart).$($v.FileMinorPart).$($v.FileBuildPart).$($v.FilePrivatePart)" -ne "$version.0"){throw 'Installer version mismatch'}
}
foreach($path in @($standalone,$module,$bridge,$compiledBridge)){Assert-X64Pe $path}
if((Get-Sha256 $bridge) -ne (Get-Sha256 $compiledBridge)){throw 'Bundled MIDI helper is stale; rebuild the entire solution'}
# Version metadata must agree with the version in CMake (JUCE writes Win32 version resources).
foreach($path in @($standalone,$module,$bridge)){
    $fileVersion=[Diagnostics.FileVersionInfo]::GetVersionInfo($path)
    $actual="$($fileVersion.FileMajorPart).$($fileVersion.FileMinorPart).$($fileVersion.FileBuildPart)"
    if($actual -ne $version){throw "Version mismatch for $path (expected $version, found $actual); rebuild Release"}
}
# No arbitrary build tree, test fixtures, SDKs, screenshots or private evidence.
# Copy the complete expected Windows VST3 bundle and refuse surprising contents.
$allowed=@($moduleRel,$bridgeRel,'Contents\Resources\moduleinfo.json','Contents\moduleinfo.json','desktop.ini','Plugin.ico')
$bundleFiles=@(Get-ChildItem -LiteralPath $bundle -Recurse -Force -File)
foreach($f in $bundleFiles){
    if($f.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Unexpected reparse point: $($f.FullName)"}
    $relative=$f.FullName.Substring($bundle.Length+1)
    if($relative -notin $allowed){throw "Unexpected VST3 bundle file: $relative (review before packaging)"}
}
# No symlinks/junctions, including the root, when reading the staging inputs.
foreach($dir in @((Get-Item -LiteralPath $bundle)) + @(Get-ChildItem -LiteralPath $bundle -Recurse -Force -Directory)){
    if($dir.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "Unexpected reparse directory: $($dir.FullName)"}
}
if($ValidateOnly){Write-Host "Verified Release binary versions and bundle: $version";return}
# Require an explicitly supplied, Microsoft-signed redistributable for offline packages.
$redist=Join-Path $PSScriptRoot 'prerequisites\vc_redist.x64.exe'
if(!(Test-Path -LiteralPath $redist -PathType Leaf)){throw 'Missing Release/prerequisites/vc_redist.x64.exe; see V0991.md'}
$sig=Get-AuthenticodeSignature -LiteralPath $redist
if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch '(?:^|,\s*)CN=Microsoft Corporation(?:,|$)'){throw 'Redistributable must have a valid Microsoft Corporation signature'}
$rv=[Diagnostics.FileVersionInfo]::GetVersionInfo($redist)
$runtimeVersion="$($rv.FileMajorPart).$($rv.FileMinorPart).$($rv.FileBuildPart).$($rv.FilePrivatePart)"
if($rv.FileMajorPart -ne 14 -or $rv.FileMinorPart -lt 50){throw "Expected current Visual C++ v14 runtime for VS 2026: $runtimeVersion"}
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){throw 'Visual Studio C++ tools required for dependency audit'}
$dump=Get-ChildItem (Join-Path $vs 'VC\Tools\MSVC') -Directory | Sort-Object {[version]$_.Name} -Descending | ForEach-Object {Join-Path $_.FullName 'bin\Hostx64\x64\dumpbin.exe'} | Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
if(!$dump){throw 'dumpbin not found'}
$dependencyReport=@()
foreach($binary in @($standalone,$module,$bridge)){
    $dependencyReport+=@("=== $([IO.Path]::GetFileName($binary)) ===")
    $lines=& $dump /DEPENDENTS $binary
    if($LASTEXITCODE -ne 0){throw "Dependency audit failed: $binary"}
    if(($lines -join "`n") -match '(?im)^\s*(?:MSVCP|VCRUNTIME|UCRTBASE)\w*D\.DLL\s*$'){throw "Debug runtime dependency: $binary"}
    $dependencyReport+=$lines
}
$dist=Join-Path $root 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$token=[guid]::NewGuid().ToString('N')
# Work in a private new directory and only publish a completed candidate locally.
$work=Join-Path $dist ('.staging-'+$token)
$final=Join-Path $dist ($name+'-'+$token.Substring(0,8))
$payload=Join-Path $work 'payload'
$artifacts=Join-Path $work 'artifacts'
function Copy-Checked([string]$From,[string]$To){
    if(!(Test-Path -LiteralPath $From -PathType Leaf)){throw "Missing package input: $From"}
    New-Item -ItemType Directory -Path (Split-Path -Parent $To) -Force | Out-Null
    Copy-Item -LiteralPath $From -Destination $To
    if((Get-Sha256 $From) -ne (Get-Sha256 $To)){throw "Copied file differs: $To"}
}
try{
    New-Item -ItemType Directory -Path $payload,$artifacts -Force | Out-Null
    Copy-Checked $standalone (Join-Path $payload 'Standalone\SY85 Studio.exe')
    foreach($f in $bundleFiles){
        $relative=$f.FullName.Substring($bundle.Length+1)
        Copy-Checked $f.FullName (Join-Path $payload ('VST3\SY85 Studio.vst3\'+$relative))
    }
    foreach($doc in @('QuickStart.txt','UserGuide.md','KnownIssues.md','ThirdPartyNotices.md','ProjectLicense.md')){
        Copy-Checked (Join-Path $root "Docs\$doc") (Join-Path $payload "Docs\$doc")
    }
    foreach($font in @('Barlow-OFL.txt','DMMono-OFL.txt')){
        Copy-Checked (Join-Path $root "Assets\fonts\$font") (Join-Path $payload "Docs\Licenses\$font")
    }
    Copy-Checked (Join-Path $root 'LICENSE') (Join-Path $payload 'Docs\Licenses\AGPL-3.0.txt')
    foreach($license in @('GPL-3.0.txt','InnoSetup.txt')){
        Copy-Checked (Join-Path $root "Docs\Licenses\$license") (Join-Path $payload "Docs\Licenses\$license")
    }
    . (Join-Path $PSScriptRoot 'DependencyNotices.ps1')
    foreach($rel in (Get-SY85NoticePaths -ProjectRoot $root)){
        Copy-Checked (Join-Path $root $rel) (Join-Path $payload $rel)
    }
    Copy-Checked (Join-Path $root 'Docs/SourceAccess.txt') (Join-Path $payload 'Docs/SourceAccess.txt')
    Copy-Checked (Join-Path $PSScriptRoot 'READ-ME.txt') (Join-Path $payload 'READ-ME.txt')
    Copy-Checked $redist (Join-Path $payload 'Prerequisites\vc_redist.x64.exe')
    $dependencyReport | Set-Content -LiteralPath (Join-Path $payload 'Docs\RuntimeDependencies.txt') -Encoding UTF8
    $manifest=@{}
    $payloadFiles=@(Get-ChildItem -LiteralPath $payload -Recurse -Force -File)
    foreach($f in $payloadFiles){$manifest[$f.FullName.Substring($payload.Length+1).Replace('\','/')]=Get-Sha256 $f.FullName}
    $manifest.GetEnumerator() | Sort-Object Name | ForEach-Object {"$($_.Value)  $($_.Name)"} |
        Set-Content -LiteralPath (Join-Path $payload 'PAYLOAD-SHA256.txt') -Encoding Ascii
    $zip=Join-Path $artifacts "$name-portable.zip"
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($payload,$zip,[IO.Compression.CompressionLevel]::Optimal,$false)
    # Verify decompressed bytes and exact entry list, including the manifest.
    $archive=[IO.Compression.ZipFile]::OpenRead($zip)
    try{
        $manifest['PAYLOAD-SHA256.txt']=Get-Sha256 (Join-Path $payload 'PAYLOAD-SHA256.txt')
        $seen=@{}
        foreach($entry in $archive.Entries){
            $entryName=$entry.FullName.Replace('\','/')
            if(!$manifest.ContainsKey($entryName) -or $seen.ContainsKey($entryName)){throw "Unexpected/duplicate ZIP entry: $entryName"}
            $s=$entry.Open()
            try{$hash=(Get-FileHash -InputStream $s -Algorithm SHA256).Hash.ToLowerInvariant()}finally{$s.Dispose()}
            if($hash -ne $manifest[$entryName]){throw "ZIP byte verification failed: $entryName"}
            $seen[$entryName]=$true
        }
        if($seen.Count -ne $manifest.Count){throw 'ZIP entry count mismatch'}
    }finally{$archive.Dispose()}
    if($IsccPath){
        & $IsccPath "/DAppVersion=$version" "/DRuntimeVersion=$runtimeVersion" "/DPayloadDir=$payload" "/DOutputDir=$artifacts" `
            "/DStandaloneSHA=$($manifest['Standalone/SY85 Studio.exe'])" `
            "/DVstSHA=$($manifest['VST3/SY85 Studio.vst3/Contents/x86_64-win/SY85 Studio.vst3'])" `
            "/DBridgeSHA=$($manifest['VST3/SY85 Studio.vst3/Contents/Resources/SY85Bridge.exe'])" (Join-Path $PSScriptRoot 'SY85Studio.iss')
        if($LASTEXITCODE -ne 0){throw 'Installer compilation failed'}
        $setup=Join-Path $artifacts "$name-setup.exe"
        if(!(Test-Path -LiteralPath $setup -PathType Leaf)){throw 'Installer output missing'}
        # Inno Setup 6 may make a 32-bit installer that installs x64 payloads.
        Assert-SetupPe $setup
    }elseif(!$SkipInstaller){
        Write-Warning 'Inno Setup was not found; created and verified the portable candidate only. Install Inno Setup 6.3+ or pass -IsccPath to compile setup.'
    }
    $expectedArtifacts=@("$name-portable.zip")
    if($IsccPath){$expectedArtifacts+=@("$name-setup.exe")}
    $actualArtifacts=@(Get-ChildItem -LiteralPath $artifacts -Force)
    if($actualArtifacts.Count -ne $expectedArtifacts.Count -or @($actualArtifacts | Where-Object {$_.PSIsContainer -or $_.Name -notin $expectedArtifacts}).Count){throw 'Unexpected staged release artifacts'}
    Get-ChildItem -LiteralPath $artifacts -File | Sort-Object Name |
        ForEach-Object {"$(Get-Sha256 $_.FullName)  $($_.Name)"} |
        Set-Content -LiteralPath (Join-Path $artifacts 'SHA256SUMS.txt') -Encoding Ascii
    # Payload is a temporary staging tree; deliver only candidate artifacts.
    Move-Item -LiteralPath $artifacts -Destination $final
    Write-Host "Verified local release candidates: $final"
    Get-ChildItem -LiteralPath $final -File | Select-Object Name,Length
}finally{
    if(Test-Path -LiteralPath $work){Remove-Item -LiteralPath $work -Recurse -Force}
}
