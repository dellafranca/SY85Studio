"""Check wiring, distinct from visual Windows testing."""
import hashlib, sys, zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
def section(start,end):
    return s.split(start,1)[1].split(end,1)[0]
prepare=section('void prepareStandaloneWindow(){','void fitWings(')
assert prepare.index('!processor.standalone()') < prepare.index('windowPrepared=true') < prepare.index('setCurrentRenderingEngine(i)')
assert 'setBackgroundColour' in prepare and 'getAvailableRenderingEngines()' in prepare
assert 'Window renderer | ' in prepare
fit=section('void fitWings(', 'void showSamplePage(')
assert fit.index('layoutWorkspace(true)') < fit.index('setTopLeftPosition') < fit.index('performAnyPendingRepaintsNow')
assert 'processor.standalone()?getTopLevelComponent():nullptr' in fit
fast=fit.split('if(pref.reserveSides&&',1)[1].split('return;',1)[0]
assert 'setSideVisibility();' in fast and 'layoutDiagnostics();' not in fast
visible=section('void setSideVisibility(){','void layoutWorkspace(')
assert visible.count('setVisible(')==4
for term in ['setSize(', 'setBounds(', 'setResizeLimits(', 'repaint(', 'sendMidi(']:
    assert term not in fast+visible,term
assert 'if(columns.browserWidth>0)' in s and 'if(columns.diagnosticsWidth>0)' in s
assert 'pref.reserveSides=choice!=5;' in s and 'setSideVisibility();' in fast
print('PASS standalone renderer guard, final presentation order and visibility-only path (source checks)')
if len(sys.argv)>1:
    archive=Path(sys.argv[1])
    assert hashlib.sha256(archive.read_bytes()).hexdigest()=='0254184716572a518406b3f3f26e598ceca134bca1c75c2e9082d0740f5806e4'
    with zipfile.ZipFile(archive) as z:
        diff={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
        assert diff=={'Source/WorkspaceLayout.h','Tests/WorkspaceLayoutTests.cpp','Source/Plugin.cpp','CMakeLists.txt'},diff
        old=z.read('Source/Plugin.cpp').decode()
        assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
    print('PASS original v0.59 archive, expected changed files and unchanged processor')
