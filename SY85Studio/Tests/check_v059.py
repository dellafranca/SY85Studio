"""Opening size integration and optional baseline comparison."""
import hashlib,sys,zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
assert s.count('sy85::ui::openingHeight(')==1
assert s.index('p.workspace.width=std::min(')<s.index('sy85::ui::openingHeight(')<s.index('setSize(sy85::ui::scaledWidth(opening.total()')
assert 'usableHeight=display->userArea.getHeight()' in s
assert 'workspaceBodyHeight(showPerformance,effectsVisible(),showWaves,showEnvelope)' in s
assert ('setSize(width,getHeight())' in s or 'setSize(width,plan.height)' in s)
print('PASS opening calculation after zoom, shared body sizing and stable panel toggle height')
if len(sys.argv)>1:
    path=Path(sys.argv[1])
    assert hashlib.sha256(path.read_bytes()).hexdigest()=='e52862eb32e329a26e8dfe0b928719241633b2cbf237e46931ed2cd20deb12aa'
    with zipfile.ZipFile(path) as z:
        changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
        assert changed=={'Source/WorkspaceLayout.h','Tests/WorkspaceLayoutTests.cpp','Source/Plugin.cpp','CMakeLists.txt'},changed
        assert z.read('Source/Plugin.cpp').decode().split('class Editor final')[0]==s.split('class Editor final')[0]
    print('PASS verified v0.58 archive, changed file list and unchanged processor')
