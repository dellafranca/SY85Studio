"""Fixed-centre wiring and exact parent lineage; no simulated JUCE renderer."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
h=(root/'Source/WorkspaceLayout.h').read_text()
assert 'bool reserveSides=false;' in h
assert 'expandEditor' not in h+s
assert 'Fill available space' not in s
assert 'return workspaceColumns(p);' in h.split('constexpr WorkspaceColumns contentColumns',1)[1].split('constexpr int scaledWidth',1)[0]
assert 'workspaceMinWidth,' in h.split('constexpr WorkspaceColumns workspaceColumns',1)[1].split('constexpr WorkspaceColumns contentColumns',1)[0]
assert 'wingsOnly?savedCentre:centreFor(outer,logical)' in h
assert 'Fixed centre - resize window' in s and 'Fixed centre - reserve side space' in s
fit=s.split('void fitWings(',1)[1].split('void showSamplePage(',1)[0]
assert 'const auto plan=wingResize(pref,previousLeft,getHeight());' in fit
assert 'setSize(width,plan.height);' in fit
assert 'batch(batchingWings,true)' in fit and 'layoutWorkspace(true);' in fit
assert 'if(!batchingWings)layoutWorkspace(false)' in s
fixed=fit.split('if(pref.reserveSides&&',1)[1].split('return;',1)[0]
assert 'setSideVisibility();' in fixed and 'layoutWorkspace' not in fixed
layout=s.split('void layoutWorkspace(bool wingsOnly){',1)[1]
assert 'const int centre=layoutCentre(getWidth(),logicalWidth,processor.workspace.width,wingsOnly);' in layout
assert 'if(viewportReady&&!wingsOnly){processor.workspace.width=centre;' in layout
assert 'editorViewport.getWidth()==r.getWidth()' in layout and 'if(reuseBody)return;' in layout
assert 'placeholders=processor.workspace.reserveSides;' in s
assert '" px | window "' in s
assert not any(x in fit+fixed for x in ('sendMidi(', 'transmit(', 'queueSysEx(', 'setCurrentRenderingEngine('))
print('PASS fixed centre default, expanding mode removed, retained scale, batched outer resize, and reserved visibility-only fallback')
if len(sys.argv)>1:
 f=Path(sys.argv[1])
 assert hashlib.sha256(f.read_bytes()).hexdigest()=='cc44d5a75337d53c2938f81d906447a63b2d84cb9268d12f13ccf72b4f32d74a'
 with zipfile.ZipFile(f) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  allowed={'CMakeLists.txt','BUILD.md','Source/WorkspaceLayout.h','Source/Plugin.cpp','Tests/WorkspaceLayoutTests.cpp','Tests/check_v057.py','Tests/check_v058.py','Tests/check_v059.py','Tests/check_v060.py','Tests/check_v061.py','Tests/check_v062.py'}
  assert changed==allowed,changed
  old=z.read('Source/Plugin.cpp').decode()
  assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
  def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
  for a,b in [
   ('void prepareStandaloneWindow(){','void fitWings('),
   ('bool sendMidi(', 'void startSds('),
   ('void requestMulti(', 'void requestPerformance('),
   ('void requestPerformance(', 'void showHardwareBrowser('),
   ('void transmit(){','void timerCallback()'),
   ('void paint(juce::Graphics& g) override {','void paintVoiceStrips(')]:
   # There are nested paint methods earlier; the final chassis paint is
   # separately compared below.
   if a.startswith('void paint('):continue
   assert section(old,a,b)==section(s,a,b),a
  def lastpaint(src):return src.rsplit('void paint(juce::Graphics& g) override {',1)[1].split('void paintVoiceStrips(',1)[0]
  assert lastpaint(old)==lastpaint(s)
 print('PASS exact v0.64 source lineage, unchanged MIDI/processor, Windows renderer setup and paint implementation')
