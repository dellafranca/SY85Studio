"""Check current JUCE wiring and optionally compare with the original v0.56 ZIP."""
import hashlib,sys,zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
def part(src,a,b):return src.split(a,1)[1].split(b,1)[0]
body=s.split('void resized() override{')[-1]
assert body.index('r.removeFromLeft(columns.browserWidth)')<body.index('auto heading=')<body.index('lcd.setBounds')
assert 'if(showLibrary){librarian.setBounds(r);return;}' in body
assert 'samplePage.setBounds(r)' in body and 'editorViewport.setVisible(editing)' in body
assert 'r.removeFromTop(libraryHeight)' not in body
assert 'editorViewport.setScrollBarsShown(true,false)' in s
assert 'fitWings(previousLeft)' in s and ('setSize(width,getHeight())' in s or 'setSize(width,plan.height)' in s)
assert 'fitWings(' in part(s,'diagnostics.onClick=', 'scan();restoreSession();')
assert 'processor.standalone()?getTopLevelComponent():nullptr' in s
assert 'Local edits | Patch actions' in s
sync=part(s,'  tickExit();\n  ','if(pendingPfLoad&&!performanceDeadline')
for guard in ['followSynth.getToggleState()', 'voice.getSize()==0','perfState.raw.empty()', '!dirty','!slotUnconfirmed','!libraryBusy()', '!processor.isNative()', 'hardwareRead=true','requestCurrentVoice()', 'requestPerformance()']:
 assert guard in sync,guard
assert not any(x in sync for x in ['transmit','markHardwareReady','armPerformanceLive','sendMidi','selectProgram'])
print('PASS v0.57 wing sizing, dedicated workspaces, guarded connection read')
if len(sys.argv)>1:
 archive=Path(sys.argv[1])
 assert hashlib.sha256(archive.read_bytes()).hexdigest()=='fc0a7b2b13e19c9dab4641bf81bb716d236be3ae699ddc5d48b34f4d4a23ffce'
 allowed={'CMakeLists.txt','Source/WorkspaceLayout.h','Source/Plugin.cpp','Source/HardwareBrowser.h','Source/LibrarianPanel.h','Tests/WorkspaceLayoutTests.cpp','Tests/check_v053_ui.py','Tests/check_v055_ui.py'}
 with zipfile.ZipFile(archive) as z:
  for f in z.infolist():
   if f.is_dir():continue
   assert (root/f.filename).is_file() and (f.filename in allowed or (root/f.filename).read_bytes()==z.read(f)),f.filename
  old=z.read('Source/Plugin.cpp').decode()
  assert old.split('class Editor final')[0]==s.split('class Editor final')[0]
  for a,b in [('bool sendMidi(', 'void startSds('),('void requestPerformance(', 'void showHardwareBrowser('),('void requestCurrentVoice()', 'bool chooseEffectType('),('void transmit(){','void timerCallback()'),('performancePanel.onEdit=', 'performancePanel.onCapture=')]:
   assert part(old,a,b)==part(s,a,b),a
 print('PASS v0.56 lineage, processor, host state, MIDI gate, layer switches and explicit send paths')
