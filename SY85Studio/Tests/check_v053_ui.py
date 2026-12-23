"""Check source integration and complete archive lineage. Not a JUCE GUI test."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
p=(root/"Source/PerformancePanel.h").read_text()
plugin=(root/"Source/Plugin.cpp").read_text()
graph=(root/"Source/PerformanceRangeView.h").read_text()
lamp=p.split("class LayerLamp final",1)[1].split("static constexpr size_t enabledRow",1)[0]
assert "public juce::Button" in lamp and "paintButton(" in lamp and "fillEllipse" in lamp
assert "drawText" not in lamp and "setClickingTogglesState(false)" in lamp
assert "●" not in p and "○" not in p
assert "layerLamps[l].setToggleState(enabled,juce::dontSendNotification)" in p
assert "pf::change(snapshot,l,pf::Field::enabled,1-pf::value" in p
assert "class MusicalSlider" in p and "getTextFromValue" in p and "getValueFromText" in p
assert "slider.updateText()" in p and "MusicalValue::pan" in p and "MusicalValue::note" in p
assert "pf::factoryVoiceAt(bank,n)" in p and "Unmapped "+'"+juce::String(raw)' in p
assert "banks[l].setEnabled(internal&&!busy)" in p
assert "keyRanges.onEndpoint" in p and "pf::change(snapshot,l,lo?pf::Field::noteLow:pf::Field::noteHigh,n)" in p
assert "rangeEndpoint" in graph and "dragLayer=-1" in graph
assert "if(snapshot!=b||isBusy)cancelRanges()" in p
assert "keyRanges.cancelDrag();" in p and "for(auto& x:keys)x.cancelDrag();" in p
assert "fxRouting.addItem(" in p and "pf::changeCommon(snapshot,1" in p
assert 'voiceEditorButton{"Voice"},performanceButton{"Performance"}' in plugin
assert "append(juce::String(sy85::pf::layerReferenceDiagnostic(frame,l)))" in plugin
handler=plugin.split("performancePanel.onEdit=",1)[1].split("performancePanel.onCapture=",1)[0]
assert handler.index("if(!showPerformance||libraryBusy()||slotUnconfirmed)return false;") < handler.index("if(!processor.editPerformance(expected,b))return false;")
assert handler.index("before.live&&before.confirmed&&hasInput()&&hasOutput()&&!processor.isNative()") < handler.index("transmitPerformance();")
assert "sendMidi" not in p and "sendMidi" not in graph
print("PASS: vector LED, musical value conversion, guarded named selectors, range editing, FX routing and passive editor tabs")
if len(sys.argv)>1:
 archive=Path(sys.argv[1]);permitted={"Source/Plugin.cpp","Source/PerformancePanel.h","Source/PerformanceVoiceNames.h","Source/EditorLayout.h","Source/StudioLook.h","Tests/PerformanceTests.cpp","Tests/EditorLayoutTests.cpp","Tests/run_portable.py","CMakeLists.txt"}
 with zipfile.ZipFile(archive) as z:
  changed=[]
  for i in z.infolist():
   if i.is_dir():continue
   f=root/i.filename
   assert f.is_file(),i.filename
   if f.read_bytes()!=z.read(i):
    assert i.filename in permitted,i.filename
    changed.append(i.filename)
  before=z.read("Source/Plugin.cpp").decode().split("class Editor final")[0]
  assert before==plugin.split("class Editor final")[0],"Processor changed"
 print("PASS: baseline source, bridge, wire encoders and processor preserved except enumerated UI/test changes:",", ".join(sorted(changed)))
 print("Baseline SHA256:",hashlib.sha256(archive.read_bytes()).hexdigest())
