"""Exact-parent and source wiring checks; does not test JUCE or Windows display."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
p=(root/'Source/PerformancePanel.h').read_text()
wing=(root/'Source/StandaloneWing.h').read_text()
h=(root/'Source/WindowsWingPaint.h').read_text()
layout=(root/'Source/WorkspaceLayout.h').read_text()
fit=s.split('void fitWings(',1)[1].split('void showSamplePage(',1)[0]
assert fit.index('syncDetachedWings(false);return;')<fit.index('setSize(width,plan.height);')
assert 'pref.detachedSides&&logicalWidth==workspaceMinWidth&&previousLeft==0' in fit
assert 'if(p.detachedSides)' not in layout or 'contentColumns' in layout
dock=s.split('void syncDetachedWings(',1)[1].split('void componentMovedOrResized(',1)[0]
assert 'processor.standalone()' in dock and 'ownsMessageThreadWindow(hwnd)' in dock
assert 'wing.stage.addAndMakeVisible(surface)' in dock and 'wing.stage.addAndMakeVisible(divider)' in dock
assert 'wing.geometry(' in dock and 'wing.reveal(true)' in dock and 'if(failed)return;' in dock
assert 'owner->setBounds(' not in dock and 'owner->setSize(' not in dock
assert 'setVisible(false);addToDesktop(0)' in wing and 'linkOwnedWindow(selectedHwnd,owner)' in wing
assert 'setOpaque(true)' in wing and 'paintBoundary.attach(selectedHwnd)' in wing
assert 'GetWindow(pane,GW_OWNER)==owner' in h and 'GetWindowLongPtrW(owner,GWL_STYLE)&WS_CHILD' in h
assert 'log.setColour(juce::TextEditor::textColourId,StudioLook::accent());' in s
assert 'centreSurface.setOpaque(true);centreSurface.setBufferedToImage(true);' in s
assert 'Bank "+juce::String(bank+1)+" (reference)' in p and 'layerReferenceDiagnostic(snapshot,l)' in p
assert 'banks[l].setEnabled(assignable&&pf::layerUiEditable(snapshot,l,busy))' in p
assert 'slider.setEnabled(pf::layerUiEditable(snapshot,l,busy)' in p
assert 'layerLamps[l].setEnabled(ok&&!busy)' in p
assert p.count('!pf::layerUiEditable(snapshot,l,busy)')>=5
assert 'layerUiEditable(snapshot,dragLayer,busy)' in (root/'Source/PerformanceRangeView.h').read_text()
print('PASS standalone independent wing early exit, native owner guard, cached centre, amber log and inactive layer UI guards')
if len(sys.argv)>1:
 f=Path(sys.argv[1])
 assert hashlib.sha256(f.read_bytes()).hexdigest()=='c8a1c6aa883d7828fa250f6c902e93c0cd18e542fec82c144d4ca8bc1e6c82ba'
 with zipfile.ZipFile(f) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  expected={'BUILD.md','CMakeLists.txt','Source/Plugin.cpp','Source/WorkspaceLayout.h','Source/WindowsWingPaint.h','Source/Performance.h','Source/PerformancePanel.h','Source/PerformanceRangeView.h','Source/LayerRangeSlider.h','Tests/PerformanceTests.cpp','Tests/WorkspaceLayoutTests.cpp','Tests/WindowsWingPaintTests.cpp'}
  assert changed==expected,changed
  old=z.read('Source/Plugin.cpp').decode()
  assert old.split('class Editor final')[0]==s.split('class Editor final')[0].replace('#include "StandaloneWing.h"\n','')
  def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
  for a,b in [('bool sendMidi(', 'void append('),
              ('void requestMulti(', 'void requestPerformance('),
              ('void requestPerformance(', 'void showHardwareBrowser('),
              ('void transmit(){','void timerCallback()'),
              ('  pollBridge();',' void updateRoutingControls(){')]:
   assert section(old,a,b)==section(s,a,b),a
 print('PASS exact v0.67 lineage, processor and guarded MIDI/SysEx transport unchanged')
