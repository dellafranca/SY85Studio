from pathlib import Path
root=Path(__file__).resolve().parents[1]
assert 'VERSION 1.0.0' in (root/'CMakeLists.txt').read_text()
find=(root/'Release/Find-InnoSetup.ps1').read_text()
assert "Join-Path $env:LOCALAPPDATA 'Programs'" in find
assert "@('Inno Setup 6')" in find
iss=(root/'Release/SY85Studio.iss').read_text()
assert 'Security: Longint' in iss and 'LONG_PTR' not in iss
assert 'OpenExistingFile(Path, $C0000000, 0, 0, 3, $80, 0)' in iss
print('PASS v0.99 installer source checks (not Windows execution)')
