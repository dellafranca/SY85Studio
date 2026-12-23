"""Check exact parent, native docking wiring, and untouched MIDI/codec logic."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
h=(root/'Source/WindowsWingPaint.h').read_text()
w=(root/'Source/StandaloneWing.h').read_text()
l=(root/'Source/WorkspaceLayout.h').read_text()
p=(root/'Source/PerformancePanel.h').read_text()
def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
dock=section(s,' void syncDetachedWings(', ' void componentMovedOrResized(')
assert 'getDisplayForRect' not in dock and 'userArea' not in dock
assert 'wing.seedGeometry(' in dock and 'alignOwnedWings(hwnd,left.native,right.native)' in dock
assert dock.index('alignOwnedWings(')<dock.index('wing.reveal(true)')
assert 'owner->setBounds(' not in dock and 'owner->setSize(' not in dock
assert 'processor.standalone()' in dock and 'ownsMessageThreadWindow(hwnd)' in dock
assert 'if(!pending.native.pane)return;' in dock
assert 'if(!isOnDesktop())setBounds(rect)' in w
assert w.count('setBounds(rect)')==1
assert 'if(!move&&!size)continue;' in h and 'if(count==0)return true;' in h
assert 'SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER' in h and 'SWP_NOSIZE' in h
assert '::GetWindow(spec.pane,GW_OWNER)!=owner' in h and 'spec.pane==owner' in h
assert '::BeginDeferWindowPos(count)' in h and '::EndDeferWindowPos(batch)' in h
assert 'std::clamp' not in section(l,'constexpr DockRect dockWing(', 'constexpr int workspaceContentWidth')
assert 'Bank "+juce::String(bank+1),100' in p and 'layerReferenceDiagnostic(snapshot,l)' in p
assert 'log.setColour(juce::TextEditor::textColourId,StudioLook::accent());' in s
assert 'centreSurface.setOpaque(true);centreSurface.setBufferedToImage(true);' in s
print('PASS exact-edge docking, native owned-pane batching, no geometry calls at rest, cached centre and bank label wiring')
if len(sys.argv)>1:
 f=Path(sys.argv[1])
 assert hashlib.sha256(f.read_bytes()).hexdigest()=='d9389b3c3607c88252afcf970d9d903e025804af6416ab4f03a49d94face256a'
 with zipfile.ZipFile(f) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  expected={'BUILD.md','CMakeLists.txt','Source/Plugin.cpp','Source/WorkspaceLayout.h','Source/WindowsWingPaint.h','Source/StandaloneWing.h','Source/PerformancePanel.h','Tests/WorkspaceLayoutTests.cpp','Tests/WindowsWingPaintTests.cpp'}
  assert changed==expected,changed
  old=z.read('Source/Plugin.cpp').decode()
  assert old.replace(section(old,' void syncDetachedWings(', ' void componentMovedOrResized('),dock).replace('versionLabel.setText("0.68"','versionLabel.setText("0.69"')==s
  old_panel=z.read('Source/PerformancePanel.h').decode()
  assert old_panel.replace('+" (reference)",100)',',100)')==p
  current={str(path.relative_to(root)) for path in root.rglob('*') if path.is_file() and '__pycache__' not in path.parts}
  assert current-set(z.namelist())=={'Tests/check_v069.py','V069.md','V069-tests.txt'},current-set(z.namelist())
 print('PASS v0.68 exact-parent lineage; processor, MIDI/SysEx, bank bytes, recall, layers and Multi unchanged')
