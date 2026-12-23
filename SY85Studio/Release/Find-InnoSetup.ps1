# Shared compiler discovery; no installation or network access.
function Find-InnoSetup([string]$Path='') {
    if($Path){
        if(!(Test-Path -LiteralPath $Path -PathType Leaf)){throw "ISCC.exe not found: $Path"}
        return (Get-Item -LiteralPath $Path).FullName
    }
    $found=Get-Command ISCC.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if($found){return $found.Source}
    foreach($base in @(${env:ProgramFiles(x86)},$env:ProgramFiles, $(if($env:LOCALAPPDATA){Join-Path $env:LOCALAPPDATA 'Programs'}))){
        if(!$base){continue}
        foreach($edition in @('Inno Setup 6')){
            $candidate=Join-Path $base "$edition\ISCC.exe"
            if(Test-Path -LiteralPath $candidate -PathType Leaf){return $candidate}
        }
    }
    return ''
}
