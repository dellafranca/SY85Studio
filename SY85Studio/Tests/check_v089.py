from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
cpp=(root/'Source/Plugin.cpp').read_text()
bridge=(root/'Bridge/NativeBridge.cpp').read_text()
cmake=(root/'CMakeLists.txt').read_text()
effects=(root/'Source/EffectsPanel.h').read_text()
assert 'VERSION 0.89.0' in cmake
assert 'PLUGIN_CODE Sy85 FORMATS VST3 Standalone' in cmake and 'PLUGIN_CODE SyFx FORMATS VST3' in cmake
assert 'previewEnd=nowMs()+4500' not in cpp and 'if(previewEnd&&nowMs()>=previewEnd)' in cpp
assert 'full?sendPreviewBuffer(previewBase):sendReference' in cpp
assert 'previewEnd=previewBufferAt+300' in cpp
assert 'multiLive.arm(hardware)&&multiLive.settled(saved)' in cpp
assert 'Hardware differs; no automatic mixer writes' in cpp
assert 'fx::observe' in cpp and 'chooseEffectCommand' in cpp
assert 'fx::captureReport(snapshot,baseline)' in effects
assert 'manuallyDisconnected()||window->panel->reconnectSaved()' in bridge
assert 'setAlwaysOnTop(false)' in bridge
assert bridge.count('juce::MidiInput::openDevice(')==1
assert 'parseHostKeys' in bridge and 'hostKeyPort,"127.0.0.1"' in bridge
assert 'socket->write("127.0.0.1",45886,wire.data()' in bridge
patch=json.loads((root/'Ableton/SY85KeyMonitor.maxpat').read_text())['patcher']
links=[(l['patchline']['source'][0],l['patchline']['destination'][0]) for l in patch['lines']]
assert ('in','out') in links and ('in','tap') in links and ('tap','send') in links
assert ('tap','out') not in links and ('send','out') not in links
print('PASS v0.89 integration source wiring and Max patch topology')
