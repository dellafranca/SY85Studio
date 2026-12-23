"""Check the JUCE integration at source level. Window behaviour requires runtime testing."""
import hashlib,sys,zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
h=(root/'Source/WorkspaceLayout.h').read_text()
assert 'bool reserveSides=' in h
fixed=s.split('if(pref.reserveSides&&',1)[1].split('return;',1)[0]
assert 'setSideVisibility();' in fixed
layout=s.split('void layoutWorkspace(bool wingsOnly){',1)[1].split('scrollBody.repaint();\n }',1)[0]
for token in ['setResizeLimits(', 'setTopLeftPosition(', 'setBoundsConstrained(', 'setCurrentRenderingEngine(', 'sendMidi(']:
    assert token not in fixed+layout
assert 'const auto columns=contentColumns(processor.workspace);' in layout
assert 'heading=heading.withX(margin+frame.left()).withWidth(frame.editorWidth-2*margin)' in layout
assert 'if(showLibrary){librarian.setBounds(r);return;}' in layout
assert 'editorViewport.setBounds(r);' in layout
assert 'placeholders=processor.workspace.reserveSides' in s
print('PASS stable toolbar, reserved-wing visibility and workspace source wiring')
if len(sys.argv)>1:
    f=Path(sys.argv[1])
    assert hashlib.sha256(f.read_bytes()).hexdigest()=='362c18deeabcad532928cb597320b7ccef8970aa0f7780fe916154cd7a3ae4a7'
    with zipfile.ZipFile(f) as z:
        changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
        assert changed=={'Source/Plugin.cpp','Source/WorkspaceLayout.h','Tests/WorkspaceLayoutTests.cpp','Tests/check_v058.py','Tests/check_v060.py','CMakeLists.txt'},changed
        assert z.read('Source/Plugin.cpp').decode().split('class Editor final')[0]==s.split('class Editor final')[0]
    print('PASS v0.61 archive lineage and unchanged processor')
