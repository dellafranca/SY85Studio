param([ValidateSet('Debug','Release')][string]$Configuration='Release',[string]$JuceDir="$env:USERPROFILE\OneDrive\Documents\JUCE",[string]$AsioSdkDir="",[switch]$Install,[switch]$OpenIDE,[switch]$LegacyMidiVst3,[switch]$RetireLegacyVst3,[switch]$Package,[switch]$SkipPackage,[string]$IsccPath="",[switch]$SkipInstaller,[switch]$RequireInstaller)
$ErrorActionPreference='Stop'
if ($Package -and $Configuration -ne 'Release') {throw 'Distribution candidates require -Configuration Release'}
if ($Package -and $SkipPackage) {throw 'Choose either -Package or -SkipPackage'}
$autoPackage=($Configuration -eq 'Release' -and !$SkipPackage)
if (!$autoPackage -and ($IsccPath -or $SkipInstaller -or $RequireInstaller)) {throw 'Installer options require Release packaging'}
if ($IsccPath -and $SkipInstaller) {throw 'Choose either -IsccPath or -SkipInstaller'}
if($RequireInstaller){
 if($SkipInstaller){throw 'Choose either -RequireInstaller or -SkipInstaller'}
 . (Join-Path $PSScriptRoot 'Release\Find-InnoSetup.ps1')
 $IsccPath=Find-InnoSetup $IsccPath
 if(!$IsccPath){throw 'Inno Setup 6.3+ is required. Install it or pass -IsccPath.'}
}
if($Install){
 . (Join-Path $PSScriptRoot 'Release\InstallOwnership.ps1')
 $ownership=Get-SY85InstallOwnership
 if($ownership.OwnerPresent -or $ownership.RegistrationPresent){throw 'Setup owns the installed bundle. Upgrade with setup instead of developer -Install, or uninstall setup first.'}
}
if ($LegacyMidiVst3) {throw "The legacy MIDI VST3 is retired in v0.94; use the archived v0.93 source if required."}
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'Visual Studio C++ tools not found'}
$cmake=Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (!(Test-Path "$JuceDir\CMakeLists.txt")) {throw 'JUCE source not found'}
$build=Join-Path $PSScriptRoot 'build'
$cmakeText=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'CMakeLists.txt') -Raw
if($cmakeText -notmatch 'project\(SY85Studio VERSION ([0-9]+\.[0-9]+\.[0-9]+)\b'){throw 'Cannot determine release version'}
$version=$Matches[1]
$stamp=Join-Path $build '.sy85-configured-version'
$changed=(Test-Path -LiteralPath $build) -and (!(Test-Path -LiteralPath $stamp) -or (Get-Content -LiteralPath $stamp -Raw).Trim() -ne $version)
$asioArgs=@("-DENABLE_ASIO=OFF")
if ($AsioSdkDir) { if (!(Test-Path "$AsioSdkDir/common/asio.h")) {throw "ASIO SDK common/asio.h not found"}; $asioArgs=@("-DENABLE_ASIO=ON","-DASIO_SDK_DIR=$AsioSdkDir") }
. (Join-Path $PSScriptRoot 'Bridge\DeployBridge.ps1')
$fx=Join-Path $build "SY85StudioFX_artefacts\$Configuration\VST3\SY85 Studio.vst3"
$legacy=Join-Path $build "SY85Studio_artefacts\$Configuration\VST3\SY85 Studio.vst3"
$helperRel='Contents\Resources\SY85Bridge.exe'
$helper=Join-Path $build "SY85Bridge_artefacts\$Configuration\SY85Bridge.exe"
$dest=Join-Path $env:CommonProgramFiles 'VST3'
$installedFx=Join-Path $dest 'SY85 Studio.vst3'
$installedLegacy=Join-Path $dest 'SY85 Studio Audio.vst3'
if ($Install -or $changed) {
 if (Get-Process -Name 'Ableton Live*','SY85 Studio' -ErrorAction SilentlyContinue) {
  throw 'Save and close Ableton Live, any other DAW and SY85 Studio Standalone before installing. Your project will not be closed automatically.'
 }
 # Stop only known installed helper locations. Retain configuration.
 Stop-InstalledSY85Bridge -Destination (Join-Path $env:LOCALAPPDATA 'SY85Studio\SY85Bridge.exe')
 foreach($bundle in @($installedFx,$installedLegacy,$fx,$legacy)){
  Stop-InstalledSY85Bridge -Destination (Join-Path $bundle $helperRel)
 }
}
# Preserve, rather than delete, old build trees when migrating versions.
# A clean configure prevents JUCE/VS retaining a stale Windows version resource.
if($changed){
 $backups=Join-Path $PSScriptRoot 'build-backups'
 New-Item -ItemType Directory -Path $backups -Force | Out-Null
 $oldBuild=Join-Path $backups ([guid]::NewGuid().ToString('N'))
 Move-Item -LiteralPath $build -Destination $oldBuild
 Write-Host "Archived previous build tree: $oldBuild"
}
& $cmake -S $PSScriptRoot -B $build -G 'Visual Studio 18 2026' -A x64 "-DJUCE_DIR=$JuceDir" "-DBUILD_LEGACY_MIDI_VST3=OFF" @asioArgs
if ($LASTEXITCODE) {throw 'Configure failed'}
& $cmake --build $build --config $Configuration --parallel
if ($LASTEXITCODE) {throw 'Build failed'}
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir $build -C $Configuration --output-on-failure
if ($LASTEXITCODE) {throw 'Tests failed'}
function Assert-BundledHelper([string]$Bundle) {
 $module=Join-Path $Bundle "Contents\x86_64-win\SY85 Studio.vst3"
 if (!(Test-Path -LiteralPath $module -PathType Leaf)) {throw "VST3 module missing: $module"}
 $resource=Join-Path $Bundle $helperRel
 if (Test-BridgeUpdateNeeded -Source $helper -Destination $resource) {
  throw "Complete VST3 with matching bundled bridge was not found: $Bundle"
 }
}
Assert-BundledHelper $fx
Write-Host "Compiled VST3 with bundled MIDI helper: $fx"
# All Release builds check binary metadata before installation, even if ZIP
# generation is intentionally skipped. Packaging failure does not replace installed VST.
if($Configuration -eq 'Release'){
 if($autoPackage){& (Join-Path $PSScriptRoot 'Release\Package.ps1') -IsccPath $IsccPath -SkipInstaller:$SkipInstaller -RequireInstaller:$RequireInstaller}
 else{& (Join-Path $PSScriptRoot 'Release\Package.ps1') -ValidateOnly}
}
Set-Content -LiteralPath $stamp -Value $version -Encoding Ascii
if ($Install) {
 New-Item -ItemType Directory -Force $dest | Out-Null
 # Back up both historical bundle names outside the scanner, before replacing.
 # Stage the complete new bundle first; roll back both previous names if install fails.
 $archive=Join-Path $env:LOCALAPPDATA ('SY85Studio\VST3-backups\'+[guid]::NewGuid().ToString('N'))
 New-Item -ItemType Directory -Path $archive -Force | Out-Null
 $stage=Join-Path $archive 'new'
 New-Item -ItemType Directory -Path $stage | Out-Null
 Copy-Item -LiteralPath $fx -Destination $stage -Recurse
 $stagedBundle=Join-Path $stage 'SY85 Studio.vst3'
 Assert-BundledHelper $stagedBundle
 $moved=@()
 $newInstalled=$false
 try {
  foreach($old in @($installedFx,$installedLegacy)){
   if(Test-Path -LiteralPath $old){
    Move-Item -LiteralPath $old -Destination $archive
    $moved+=@($old)
   }
  }
  Move-Item -LiteralPath $stagedBundle -Destination $dest
  $newInstalled=$true
  Assert-BundledHelper $installedFx
 } catch {
  if($newInstalled -and (Test-Path -LiteralPath $installedFx)){
   Move-Item -LiteralPath $installedFx -Destination $stage
  }
  foreach($old in $moved){
   $backup=Join-Path $archive (Split-Path $old -Leaf)
   if(Test-Path -LiteralPath $backup){Move-Item -LiteralPath $backup -Destination $dest}
  }
  throw
 }
 Write-Host "Installed SY85 Studio. Previous bundles (if any): $archive"
}
if ($OpenIDE) { $sln=Get-ChildItem $build -File | Where-Object {$_.Extension -in '.sln','.slnx'} | Select-Object -First 1; if ($sln) {Start-Process $sln.FullName} }
