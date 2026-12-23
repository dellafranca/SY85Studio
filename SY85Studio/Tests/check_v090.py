from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
cpp=(root/'Source/Plugin.cpp').read_text()
bridge=(root/'Bridge/NativeBridge.cpp').read_text()
cmake=(root/'CMakeLists.txt').read_text()
effects=(root/'Source/EffectsPanel.h').read_text()
panel=(root/'Source/PerformancePanel.h').read_text()
picker=(root/'Source/SlotPicker.h').read_text()
assert 'VERSION 0.90.0' in cmake
assert 'PLUGIN_CODE Sy85 FORMATS VST3 Standalone' in cmake and 'PLUGIN_CODE SyFx FORMATS VST3' in cmake
assert 'NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE VST3_CATEGORIES Fx' in cmake
assert 'midi.clear();return; // exact audio passthrough' in cpp
assert 'full?sendPreviewBuffer(previewBase):sendReference' in cpp and 'previewEnd=previewBufferAt+300' in cpp
assert 'previewEnd=nowMs()+4500' not in cpp
assert 'juce::TextButton hear' not in picker
assert 'listBoxItemClicked' in picker and 'selectedRowsChanged' in picker and 'intent.queue' in picker
assert 'automatic(layer&&canHear)' in picker and 'intent.cancel();stopTimer()' in picker
assert 'multiLive.arm(hardware)&&multiLive.settled(saved)' in cpp
assert 'Hardware differs; no automatic mixer writes' in cpp
assert 'fx::observe' in cpp and 'chooseEffectCommand' in cpp
assert 'fx::captureReport(snapshot,baseline)' in effects and 'captureState.canCopy(blocked)' in effects
assert 'captureState.begin();refresh()' in effects and 'voiceEffects.finishRead(true)' in cpp
assert 'performancePanel.finishEffectRead(sy85::pf::layout' in cpp
assert 'mergeMonitoredFxReadback(tx.base,tx.held,reply' in cpp
assert 'processor.rememberPerformance(*merged,true)' in cpp
assert 'monitor=tx.held' in cpp and 'fxMaskUncertain&&!verifyOnly&&!slotRead' in cpp
assert 'if(fxMonitor){' in cpp and 'if(held.active()){fxMonitor=FxMonitorTransaction' in cpp
assert 'onEffectRouting=[this](int value){return chooseEffectRouting(value,true);}' in cpp
assert 'fxPanel.setMonitoring(m.active())' in panel
assert 'manuallyDisconnected()||window->panel->reconnectSaved()' in bridge
assert 'setAlwaysOnTop(false)' in bridge and bridge.count('juce::MidiInput::openDevice(')==1
assert 'parseHostKeys' in bridge and 'hostKeyPort,"127.0.0.1"' in bridge
patch=json.loads((root/'Ableton/SY85KeyMonitor.maxpat').read_text())['patcher']
links=[(l['patchline']['source'][0],l['patchline']['destination'][0]) for l in patch['lines']]
assert ('in','out') in links and ('in','tap') in links and ('tap','send') in links
assert ('tap','out') not in links and ('send','out') not in links
print('PASS v0.90 integration wiring; original VST3 identities, optional tap, Multi recall, bridge safeguards preserved')
