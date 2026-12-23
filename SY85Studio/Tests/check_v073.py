"""Check exact parent, narrow source change set and standalone-only wiring."""
from pathlib import Path
import hashlib, sys, zipfile
root = Path(__file__).resolve().parents[1]
def read(name):
    return (root/name).read_text()
s = read('Source/Plugin.cpp')
native = read('Source/WindowsWingPaint.h')
wing = read('Source/StandaloneWing.h')
assert 'if(initialPlacementDone||!windowPrepared||!viewportReady||!processor.standalone())return;' in s
assert s.count('centreStandaloneAtLaunch();') == 1
assert 'initialPlacementDone=true;' in s
assert 'SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER' in s
assert 'alignOwnedWings(hwnd,left.native,right.native,insets,sy85::ui::dockSeamOverlap)' in s
assert s.index('alignOwnedWings(hwnd,left.native,right.native,insets') < s.index('wing.updateCorners(hwnd,') < s.index('wing.reveal(true);')
assert 'DWMWA_EXTENDED_FRAME_BOUNDS' in native
assert 'visibleFrame(nativeRect(rect),insets)' in native
assert 'if(attempted&&lastWindow==pane&&last==next)return Change::unchanged;' in native
assert 'paintBoundary.attach(selectedHwnd)' in wing and 'setOpaque(true)' in wing
assert 'voiceBankLabel(n-1),n' in read('Source/PerformancePanel.h')
assert 'PRIVATE comctl32 user32 gdi32 dwmapi' in read('CMakeLists.txt')
print('PASS v0.73 startup-only placement, DWM visible seam, mask caching, opaque wing paint and bank label wiring')
if len(sys.argv) > 1:
    p = Path(sys.argv[1])
    assert hashlib.sha256(p.read_bytes()).hexdigest() == 'e2a13437e28bfdf3fa73c5d89fc1d78e54b9102374116184210b2f611a0e930d'
    with zipfile.ZipFile(p) as z:
        old_files = {n for n in z.namelist() if not n.endswith('/')}
        changed = {n for n in old_files if (root/n).read_bytes() != z.read(n)}
        assert changed == {
            'BUILD.md','CMakeLists.txt','Source/FactoryDirectory.h','Source/HardwareBrowser.h',
            'Source/MultiDependencies.h','Source/MultiPanel.h','Source/PerformancePanel.h',
            'Source/Plugin.cpp','Source/StandaloneWing.h','Source/WindowsWingPaint.h',
            'Source/WingCorners.h','Source/WorkspaceLayout.h','Tests/PerformanceTests.cpp',
            'Tests/WindowsWingPaintTests.cpp','Tests/WorkspaceLayoutTests.cpp'}, changed
        current = {str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        assert current-old_files == {'Source/BankLabels.h','V073.md','V073-tests.txt','Tests/check_v073.py'}, current-old_files
        old = z.read('Source/Plugin.cpp').decode()
        assert s.split('class Editor final')[0] == old.split('class Editor final')[0]
        # Outside the local native placement, diagnostic label and version,
        # the Editor body remains identical, including the transmit methods.
        start = ' #if JUCE_WINDOWS\n bool windowPrepared='
        end = ' void prepareStandaloneWindow(){'
        a = s[:s.index(start)] + s[s.index(end):]
        b = old[:old.index(start)] + old[old.index(end):]
        a = a.replace('  centreStandaloneAtLaunch();\n','').replace('versionLabel.setText("0.73"','versionLabel.setText("0.72"')
        def strip_diagnostic(t):
            return '\n'.join('RX selection label' if 'append(' in line and 'RX hardware selection |' in line else line for line in t.split('\n'))
        assert strip_diagnostic(a) == strip_diagnostic(b)
    print('PASS exact v0.72 parent, processor/transport/state unchanged, original startup PCM retained, limited UI and geometry changes only')
