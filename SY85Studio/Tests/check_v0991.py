from pathlib import Path
r=Path(__file__).resolve().parents[1]
p=(r/'Release/Package.ps1').read_text(); i=(r/'Release/SY85Studio.iss').read_text()
assert 'VERSION 1.0.0' in (r/'CMakeLists.txt').read_text()
assert 'Get-AuthenticodeSignature' in p and 'Microsoft Corporation' in p
assert 'foreach($binary in @($standalone,$module,$bridge))' in p and '/DEPENDENTS' in p
assert "Copy-Checked $redist" in p and '/DRuntimeVersion=$runtimeVersion' in p
assert 'Flags: dontcopy' in i and 'ExtractTemporaryFile' in i
prep=i.split('function PrepareToInstall')[1].split('function InitializeUninstall')[0]
assert prep.index('CheckedGuard(False)') < prep.index('RuntimeReady()') < prep.index('Exec(')
assert '3010' in prep and '1641' in prep and 'NeedsRestart := True' in prep
assert 'if not RuntimeReady()' in prep and '1638' in prep
assert 'vc_redist.x64.exe' in (r/'Release/READ-ME.txt').read_text()
print('PASS v0.99.1 packaging source checks (not Windows execution)')
