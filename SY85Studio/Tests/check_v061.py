"""Verify panel isolation wiring. Actual paint counts require JUCE."""
from pathlib import Path
import sys,zipfile,hashlib
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
assert 'bool reserveSides=' in (root/'Source/WorkspaceLayout.h').read_text()
assert 'browserSurface.addChildComponent(hardwareBrowser)' in s
assert 'midiSurface.addChildComponent(diagnosticViewport)' in s
assert 'SideSurface(){setOpaque(true)' in s
assert 'hardwareBrowser.setBounds(browserSurface.getLocalBounds())' in s
assert 'diagnosticViewport.setBounds(midiSurface.getLocalBounds())' in s
assert 'setSideVisibility();' in s.split('if(pref.reserveSides&&')[1].split('return;')[0]
assert s.count('startPanelTrace();')==2 and 'finishPanelTrace();' in s
assert 'if(traceUntil)++resizeEvents' in s and 'if(traceUntil)++bodyDraws' in s
assert 'if(traceUntil&&g.clipRegionIntersects' in s
print('PASS independent opaque panel parents, geometry and trace wiring')
if len(sys.argv)>1:
    f=Path(sys.argv[1])
    assert hashlib.sha256(f.read_bytes()).hexdigest()=='d8ac13823afc63a021d507ee4cef86742253cd4e7fd9a5711e59c2642d8282a7'
    with zipfile.ZipFile(f) as z:
        diff={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
        assert diff=={'Source/WorkspaceLayout.h','Tests/WorkspaceLayoutTests.cpp','Source/Plugin.cpp','CMakeLists.txt','Tests/check_v060.py'},diff
        old=z.read('Source/Plugin.cpp').decode()
        assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
    print('PASS v0.60 archive lineage and unchanged processor')
