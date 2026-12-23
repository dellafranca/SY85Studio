"""Exact-parent checks and source wiring; not a visual Windows rendering test."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
p=(root/'Source/PerformancePanel.h').read_text()
h=(root/'Source/WindowsWingPaint.h').read_text()
m=(root/'Source/PerformanceLive.h').read_text()
assert s.index('#include <juce_audio_utils/juce_audio_utils.h>')<s.index('#include "WindowsWingPaint.h"')
fit=s.split('void fitWings(',1)[1].split('void showSamplePage(',1)[0]
assert 'processor.standalone()?getTopLevelComponent():nullptr' in fit
assert fit.index('NativeWingPaintBatch nativeBatch')<fit.index('setSize(width,plan.height);')<fit.index('layoutWorkspace(true);')
assert fit.index('setSideVisibility();')<fit.index('NativeWingPaintBatch nativeBatch')
assert 'WM_ERASEBKGND' in h and 'WM_SETREDRAW,FALSE' in h and 'WM_SETREDRAW,TRUE' in h
assert 'RDW_NOERASE|RDW_UPDATENOW' in h and '::IsIconic(candidate)' in h
assert 'GetWindowThreadProcessId' in h and 'GetCurrentProcessId()' in h
assert 'centreSurface.setOpaque(true);centreSurface.setBufferedToImage(true);' in s
assert 'if(reuseCentre)return;' in s
assert 'log.setColour(juce::TextEditor::textColourId,StudioLook::accent());' in s
assert 'banks[l].setEnabled(assignable&&!busy);programs[l].setEnabled(assignable&&!busy);' in p
assert 'pf::selectInternalBank(snapshot,l,id)' in p and 'pf::selectReferencedSlot(snapshot,l,' in p
assert '||aliasAssignmentEdit(before,after)' in m
assert s.index('if(aliasAssignment){')<s.index('if(layer>=0){',s.index('if(aliasAssignment){'))
print('PASS standalone-only Win32 paint batch, fixed centre, amber log, alias assignment staged locally')
if len(sys.argv)>1:
 f=Path(sys.argv[1])
 assert hashlib.sha256(f.read_bytes()).hexdigest()=='e0ec3e57de83bd8de07514bcc5ea3d99e646af6482707aab74ac1c71eb74e984'
 with zipfile.ZipFile(f) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  assert changed=={'CMakeLists.txt','Source/Plugin.cpp','Source/Performance.h','Source/PerformancePanel.h','Source/PerformanceVoiceNames.h','Source/PerformanceLive.h','Tests/PerformanceTests.cpp','Tests/PerformanceLiveTests.cpp'},changed
  old=z.read('Source/Plugin.cpp').decode()
  # New Windows header in the preamble only; untouched processor implementation.
  assert old.split('class Editor final')[0]==s.split('class Editor final')[0].replace('#include "WindowsWingPaint.h"\n','')
  def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
  for a,b in [('bool sendMidi(', 'void append('),
              ('void requestMulti(', 'void requestPerformance('),
              ('void requestPerformance(', 'void showHardwareBrowser('),
              ('void transmit(){','void timerCallback()'),
              ('  pollBridge();',' void updateRoutingControls(){')]:
   assert section(old,a,b)==section(s,a,b),a
 print('PASS exact v0.66 lineage, processor and guarded transport unchanged')
