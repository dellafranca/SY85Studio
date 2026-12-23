"""Portable source and exact-v0.65 lineage checks, not a GUI render test."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
assert 'centreSurface.setOpaque(true);centreSurface.setBufferedToImage(true);' in s
assert 'centreSurface.addChildComponent(c)' in s
layout=s.split('void layoutWorkspace(bool wingsOnly){',1)[1]
assert 'centreSurface.setBounds(centreRect);' in layout
assert 'if(reuseCentre)return;' in layout
assert layout.index('if(reuseCentre)return;')<layout.index('title.setBounds')
assert 'r=juce::Rectangle<int>(0,0,columns.editorWidth,logicalHeight).reduced(margin);' in layout
assert 'if(!reuseDiagnostics)layoutDiagnostics();' in layout
assert 'showLog&&!logPaused&&logNeedsRebuild)rebuildLog();};scan();' in s
assert 'frame->getLocalPoint(&centreSurface' in s
assert 'centredTitleSpan(mid,titleSpaceX,titleSpaceW)' in s
assert 'frame->isUsingNativeTitleBar()' in s
assert 'frame->setLookAndFeel(previousWindowLook)' in s
assert 'performAnyPendingRepaintsNow' not in s
assert 'bool reserveSides=false;' in (root/'Source/WorkspaceLayout.h').read_text()
print('PASS isolated opaque centre and retained diagnostic layout, centred standalone title, deferred peer paint')
if len(sys.argv)>1:
 f=Path(sys.argv[1])
 assert hashlib.sha256(f.read_bytes()).hexdigest()=='d1de96a0916f2805357ee4aecc569512430d665c403c607c85f1e10605375f38'
 with zipfile.ZipFile(f) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  assert changed=={'CMakeLists.txt','Source/Plugin.cpp','Source/WorkspaceLayout.h','Tests/WorkspaceLayoutTests.cpp'},changed
  old=z.read('Source/Plugin.cpp').decode()
  assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
  def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
  for a,b in [('void prepareStandaloneWindow(){','void fitWings('),
              ('bool sendMidi(', 'void append('),
              ('void requestMulti(', 'void requestPerformance('),
              ('void requestPerformance(', 'void showHardwareBrowser('),
              ('void transmit(){','void timerCallback()'),
              ('  pollBridge();',' void updateRoutingControls(){')]:
   assert section(old,a,b)==section(s,a,b),a
 print('PASS exact v0.65 lineage, unchanged renderer selector, processor and MIDI/SysEx paths')
