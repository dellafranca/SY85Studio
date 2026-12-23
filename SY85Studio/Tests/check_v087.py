"""Source-level integration checks; not a substitute for a JUCE/Live build."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
cpp=(root/'Source/Plugin.cpp').read_text()
cmake=(root/'CMakeLists.txt').read_text()
panel=(root/'Source/PerformancePanel.h').read_text()
multi=(root/'Source/MultiPanel.h').read_text()
assert 'VERSION 0.87.0' in cmake
assert 'PLUGIN_CODE Sy85 FORMATS VST3 Standalone' in cmake
assert 'PLUGIN_CODE SyFx FORMATS VST3' in cmake and 'NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE VST3_CATEGORIES Fx' in cmake
assert 'SY85_AUDIO_EFFECT=1' in cmake
assert 'if(audioEffect()){' in cpp and 'midi.clear();return; // exact audio passthrough' in cpp
assert 'SY85 Studio Audio.vst3' in (root/'Build.ps1').read_text()
assert 'if(!showMulti)menu.addItem(1,request' in cpp and 'if(!showMulti)menu.addItem(2,send' in cpp
assert 'performancePanel.setSnapshot(p.raw,editBusy()' in cpp
assert 'bool editable=valid&&!working;' in multi
assert 'suppressMonitorLevel(monitor,true,b)' in cpp and 'suppressMonitorLevel(monitor,false,b)' in cpp
assert 'if(intent!=ReadIntent::verify)multiLive.reset()' in cpp
assert 'Verified Song dump: 16 mixer parts match | Live' in cpp
assert 'slider(c.pan,Field::pan,-31,31)' in multi and 'patchPan{"VCE"}' in multi
assert 'processor.canPreview())&&authorised()' in cpp and 'parsePreviewPacket' in (root/'Bridge/NativeBridge.cpp').read_text()
assert 'std::array<LayerRangeSlider,4> velocities;' in panel and 'keyRanges.onRange' in panel
assert 'performancePanel.updateKeys' in cpp and 'hostKeys.observe' in cpp and 'hardwareKeys.observe' in cpp
assert 'initialModeAllowed(processor.standalone(),perfState.recallGeneration' in cpp
assert 'explicitRequest&&ready&&!processor.standalone()' in cpp
assert 'withPatchAuthority(modeRestoreEpoch,true' in cpp and 'withPatchAuthority(epoch,false' in cpp
assert 'switchMode(false,true)' in cpp and 'switchMode(true,true)' in cpp
assert 'TX explicit factory-reference assignment | Performance edit buffer' in cpp
print('PASS v0.87 source wiring: distinct audio effect, monitoring, verification, preview, key mapping, safe explicit mode recall')
