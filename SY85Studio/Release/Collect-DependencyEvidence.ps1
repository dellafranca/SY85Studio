# Local audit only. No uploads, SDK copying, installation or network requests.
[CmdletBinding()]
param([string]$JuceDir="$env:USERPROFILE\OneDrive\Documents\JUCE",[string]$AsioSdkDir='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$cache=Join-Path $root 'build\CMakeCache.txt'
if(!(Test-Path -LiteralPath $cache -PathType Leaf)){throw 'Build first; CMakeCache.txt absent'}
$cacheText=Get-Content -LiteralPath $cache -Raw
function CacheValue([string]$Name) {
    $m=[regex]::Match($cacheText,'(?m)^'+[regex]::Escape($Name)+':[^=\r\n]+=(.*)$')
    if($m.Success){$m.Groups[1].Value.Trim()}
}
$actualJuce=CacheValue 'JUCE_DIR'
if($actualJuce){$JuceDir=$actualJuce}
$asioEnabled=(CacheValue 'ENABLE_ASIO') -eq 'ON'
if($asioEnabled){
    $actualAsio=CacheValue 'ASIO_SDK_DIR'
    if($actualAsio){$AsioSdkDir=$actualAsio}
    if(!$AsioSdkDir){throw 'ASIO build has no SDK directory in cache or parameters'}
}
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss'
$out=Join-Path $root ('release-audit\'+$stamp+'-'+[guid]::NewGuid().ToString('N').Substring(0,8))
New-Item -ItemType Directory -Path $out -Force | Out-Null
# Fingerprint the selected directories in the actual build inputs, not entire
# arbitrary user folders. No permission is inferred from this inventory.
function AuditTree([string]$Base,[string]$Name,[string[]]$Parts) {
    $basePath=(Get-Item -LiteralPath $Base).FullName.TrimEnd('\','/')
    $lines=New-Object 'System.Collections.Generic.List[string]'
    $notices=New-Object 'System.Collections.Generic.List[string]'
    foreach($part in $Parts){
        $p=Join-Path $basePath $part
        if(!(Test-Path -LiteralPath $p)){continue}
        $it=Get-Item -LiteralPath $p
        if($it.LinkType -in @("Junction","SymbolicLink")){throw "Unexpected reparse input in $Name"}
        $items=if($it.PSIsContainer){Get-ChildItem -LiteralPath $p -File -Recurse -Force}else{@($it)}
        foreach($f in $items){
            if($f.LinkType -in @("Junction","SymbolicLink")){throw "Unexpected reparse file in $Name"}
            $rel=$f.FullName.Substring($basePath.Length+1).Replace('\','/')
            $lines.Add(("{0}  {1}" -f (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant(),$rel))
            if($f.Name -match '(?i)licen[cs]e|copying|notice|copyright|spdx|^changes\.txt$'){
                $notices.Add($rel)
            }
        }
    }
    if(!$lines.Count){throw "No files fingerprinted for $Name"}
    $manifest=Join-Path $out "$Name-SHA256.txt"
    $lines | Sort-Object -Unique | Set-Content -LiteralPath $manifest -Encoding UTF8
    $notices | Sort-Object -Unique | Set-Content -LiteralPath (Join-Path $out "$Name-notices.txt") -Encoding UTF8
    "$Name selected files: $($lines.Count)"
    "$Name manifest SHA256: $((Get-FileHash -LiteralPath $manifest).Hash)"
    "$Name potential notice/SBOM files: $($notices.Count)"
}
$summary=@( & {
    '=== SY85 Studio 1.0.0 private dependency audit ==='
    "CMake generator: $(CacheValue 'CMAKE_GENERATOR')"
    "ASIO enabled: $asioEnabled"
    AuditTree $JuceDir 'JUCE' @('CMakeLists.txt','LICENSE.md','JUCE.spdx.json','modules','extras\Build')
    if($asioEnabled){AuditTree $AsioSdkDir 'ASIO' @('LICENSE.txt','changes.txt','CMakeLists.txt','README.md','common','driver','host')}
    $redist=Join-Path $PSScriptRoot 'prerequisites\vc_redist.x64.exe'
    if(Test-Path -LiteralPath $redist -PathType Leaf){
        $sig=Get-AuthenticodeSignature -LiteralPath $redist
        "Runtime version: $((Get-Item -LiteralPath $redist).VersionInfo.FileVersion)"
        "Runtime SHA256: $((Get-FileHash -LiteralPath $redist).Hash)"
        "Runtime signature: $($sig.Status)"
    }
    'Inventory only: verify exact dependency licences, full corresponding source and redistribution rights before publication.'
    "Local report directory: release-audit\$(Split-Path -Leaf $out)"
})
$summary | Set-Content -LiteralPath (Join-Path $out 'Summary.txt') -Encoding UTF8
$summary | Out-String -Width 4096 | Tee-Object -Variable result
$result | Set-Clipboard
