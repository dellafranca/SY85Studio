"""Integration source assertions, not a substitute for a Windows JUCE build."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
cpp=(root/'Source/Plugin.cpp').read_text()
cmake=(root/'CMakeLists.txt').read_text()
view=(root/'Source/PerformanceRangeView.h').read_text()
bridge=(root/'Bridge/NativeBridge.cpp').read_text()
client=(root/'Source/BridgeClient.h').read_text()
multi=(root/'Source/MultiPanel.h').read_text()
assert 'VERSION 0.88.0' in cmake
assert 'PLUGIN_CODE Sy85 FORMATS VST3 Standalone' in cmake and 'PLUGIN_CODE SyFx FORMATS VST3' in cmake
assert 'NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE VST3_CATEGORIES Fx' in cmake
assert 'midi.clear();return; // exact audio passthrough' in cpp
assert 'explicitMultiPending=true;refreshMulti()' in cpp
assert 'if(muState.active)setMultiView(false)' in cpp
assert 'multiLive.arm(hardware)&&multiLive.settled(saved)' in cpp
assert 'Hardware differs; no automatic mixer writes' in cpp
assert 'sameSongName(saved,hardware)' in cpp
assert 'pf::factoryReferenceBank(before,l)||safe->monitor.active()' in cpp
assert 'full?sendPreviewBuffer(previewBase):sendReference' in cpp
assert 'sy85::monitoredPerformance(p.raw,monitor)' in cpp
assert 'transmitPerformance(monitor.active())' in cpp and 'stopMonitor();append("Temporary M/S reset' not in cpp
assert 'msg&&msg->param==1' in cpp
assert 'handle(true);handle(false)' in view and 'MIDI LEARN - Play a key' in view
assert 'Key mapping | Drag handles' in view and view.isascii()
assert 'weights{3,5,3,3,3,7,9,17,10,13,6,7,7,7}' in multi
assert 'PassiveTap' in bridge and 'keyMonitorPacket({controllerKeys.snapshot(),controllerKeys.event()})' in bridge
assert 'parseKeyMonitorPacket' in client and 'controllerSnapshot()' in cpp and 'keyDisplay()' in cpp
assert 'previewPacket' in (root/'Source/BridgeClient.h').read_text()
print('PASS v0.88 source wiring: safe explicit Multi recall, reversible preview, M/S overlay, range feedback, passive controller telemetry')
