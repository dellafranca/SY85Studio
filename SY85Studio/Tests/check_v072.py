"""Check exact v0.71 lineage and owned-pane corner-mask source wiring."""
from pathlib import Path
import hashlib,sys,zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
w=(root/'Source/StandaloneWing.h').read_text()
h=(root/'Source/WindowsWingPaint.h').read_text()
c=(root/'Source/WingCorners.h').read_text()
assert 'if(!wing.updateCorners(hwnd,isLeft,sy85::ui::nativeWingRadius(nativeWidth,mainBounds.getWidth())))' in s
assert s.index('alignOwnedWings(hwnd,left.native,right.native)')<s.index('wing.updateCorners(hwnd,isLeft')<s.index('wing.reveal(true);')
assert 'if(attempted&&lastWindow==pane&&last==next)return Change::unchanged;' in h
assert '::GetWindow(pane,GW_OWNER)!=owner' in h and 'pane==owner' in h
assert 'const BOOL redraw=::IsWindowVisible(pane);' in h
assert '::ExtCreateRegion(nullptr,' in h and 'if(rounded&&::SetWindowRgn(pane,rounded,redraw)){shaped=true;return Change::applied;}' in h
assert 'if(rounded)::DeleteObject(rounded);' in h
assert 'if(previouslyShaped)::SetWindowRgn(pane,nullptr,redraw);' in h
assert 'setOpaque(true)' in w and 'paintBoundary.attach(selectedHwnd)' in w
assert 'corners.reset();borderRadius=0;cornerWarning=false;' in w
assert 'roundLeft,!roundLeft,roundLeft,!roundLeft' in w
assert 'if(radius!=borderRadius||roundLeft!=left)' in w
assert 'inline constexpr int wingCornerLogicalRadius=8' in c and 'wingBands(' in c
assert 'PRIVATE comctl32 user32 gdi32' in (root/'CMakeLists.txt').read_text()
print('PASS native mask before first reveal, owner/thread checks, opaque paint, mask caching, asymmetric border and GDI ownership wiring')
if len(sys.argv)>1:
 p=Path(sys.argv[1])
 assert hashlib.sha256(p.read_bytes()).hexdigest()=='4604cc72f3babcd91b0b7e0db043412e4b2d1ff41532ffb6071a07781604d30e'
 with zipfile.ZipFile(p) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  assert changed=={'BUILD.md','CMakeLists.txt','Source/Plugin.cpp','Source/StandaloneWing.h','Source/WindowsWingPaint.h','Tests/WorkspaceLayoutTests.cpp','Tests/WindowsWingPaintTests.cpp'},changed
  current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
  assert current-set(z.namelist())=={'Source/WingCorners.h','Tests/check_v072.py','V072.md','V072-tests.txt'},current-set(z.namelist())
  old=z.read('Source/Plugin.cpp').decode()
  assert s.replace('   if(!wing.updateCorners(hwnd,isLeft,sy85::ui::nativeWingRadius(nativeWidth,mainBounds.getWidth())))\n    append("Side panel corner mask unavailable | Using fallback outline");\n','').replace('versionLabel.setText("0.72"','versionLabel.setText("0.71"')==old
  old_native=z.read('Source/WindowsWingPaint.h').decode()
  new_native=h.replace(' #include "WingCorners.h"\n','')
  start=new_native.index('// Window-region cache for an independent owned pane only.')
  end=new_native.index('class StandalonePaintBoundary',start)
  assert new_native[:start]+new_native[end:]==old_native
 print('PASS exact v0.71 parent, startup clip/player, renderer and native docking/erase code, hardware MIDI/SysEx, editor modes and persistence unchanged')
