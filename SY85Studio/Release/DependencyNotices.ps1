# Verify the exact 36 notice files; return package-relative paths.
function Get-SY85NoticePaths([string]$ProjectRoot) {
    $prefix='Docs/Licenses/Dependencies/'
    $base=Join-Path $ProjectRoot $prefix
    $manifest=Join-Path $base 'NOTICE-SHA256.txt'
    $seen=@{}
    foreach($line in Get-Content -LiteralPath $manifest){
        if($line -notmatch '^([a-fA-F0-9]{64})  ((JUCE|ASIO)/[^:\\]+)$'){throw 'Malformed dependency notice manifest'}
        $hash=$Matches[1];$rel=$Matches[2]
        if((($rel -split '/') -contains '..') -or (($rel -split '/') -contains '.') -or $seen.ContainsKey($rel)){throw "Unsafe or duplicate notice: $rel"}
        $file=Join-Path $base $rel
        if((Get-FileHash -LiteralPath $file).Hash -ne $hash){throw "Dependency notice differs: $rel"}
        $seen[$rel]=$true
    }
    if($seen.Count -ne 36){throw 'Expected 36 collected dependency files'}
    foreach($rel in ($seen.Keys | Sort-Object)){ $prefix+$rel }
    $prefix+'NOTICE-SHA256.txt'
    if(!(Test-Path -LiteralPath (Join-Path $base 'Embedded-Notices.txt') -PathType Leaf)){throw 'Run final release preparation to collect embedded notices'}
    $prefix+'Embedded-Notices.txt'
}
