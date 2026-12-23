"""Verify v0.75 lineage and header-only changes."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
assert s.index('diagnostics.setBounds(actionRow(heading.removeFromRight(headerActionWidth)))')<s.index('centreHeaderNav(heading.getWidth())')
assert 'patchesButton.setBounds(actionRow(heading.removeFromLeft(navigation.cellWidth)))' in s
assert 'libraryButton.setBounds(actionRow(heading.removeFromLeft(navigation.cellWidth)))' in s
assert 'slot.withTrimmedTop(headerModeLabelHeight).reduced(2,1)' in s
print('PASS equal-width centred navigation, common row alignment and reserved right group')
if len(sys.argv)>1:
    p=Path(sys.argv[1])
    assert hashlib.sha256(p.read_bytes()).hexdigest()=='14c165a0133dce0d3341076d69679bbaa6c12a8e356bb9b3e6d1f93b2a35b030'
    with zipfile.ZipFile(p) as z:
        old_files={n for n in z.namelist() if not n.endswith('/')}
        changed={n for n in old_files if (root/n).read_bytes()!=z.read(n)}
        assert changed=={'BUILD.md','CMakeLists.txt','Source/EditorLayout.h','Source/Plugin.cpp','Tests/EditorLayoutTests.cpp'},changed
        current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        assert current-old_files=={'Tests/check_v076.py','V076.md','V076-tests.txt'},current-old_files
        old=z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
        def without_header(src):
            start=src.index('  auto identity=heading.removeFromLeft(')
            end=src.index('  r.removeFromTop(spacing);',start)
            return src[:start]+src[end:]
        assert without_header(s).replace('versionLabel.setText("0.76"','versionLabel.setText("0.75"')==without_header(old)
    print('PASS exact v0.75 parent; all mixer, MIDI activity, transport, audition, renderer and project code retained')
