"""Integration invariants for the 0.86 editor and the retained Multi path."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
browser=(root/'Source/HardwareBrowser.h').read_text()
assert 'VERSION 0.86.0' in (root/'CMakeLists.txt').read_text()
assert 'Load patch' not in browser and 'load.setBounds' not in browser
assert 'loadCurrent();' in browser and 'onLoad(p)' in browser
switch=s.split('void switchMode(bool perf)',1)[1].split('bool keyPressed',1)[0]
assert 'showSlots' not in switch and 'isVisible' not in switch
assert 'processor.programChannel()' in switch and 'selectHardwareProgram(*slot)' in switch
assert 'processor.standalone()&&!empty' in switch
assert 'initialModeAllowed(processor.standalone(),perfState.recallGeneration' in s
assert 'bridgeStatus.open=[this]{openInfo();}' in s
assert s.count('if(consumeInfo(m))continue;')==2
info=s.split('void displayInfo(',1)[1].split('bool prepareModeSwitch()',1)[0]
for forbidden in ('replaceMulti(', 'multiLive.arm(', 'rememberVoice(', 'rememberPerformance(', 'scheduleExit(', 'selectHardwareProgram('):
 assert forbidden not in info
assert 'if(autoSongScanPending&&canProbeSongSetup()){startSongScan();return;}' in s
assert 'verifiedBrowseSong==multiSong&&songModeEpoch==multiEpoch' in s
assert s.index('if(!unchanged||!processor.replaceMulti(hardware))') < s.index('if(readbackMatched&&multiLive.arm(hardware))')
assert 'disconnectMulti();readMixer.clear();multiPanel.setBackup' in s
print('PASS 0.86 mode entry, browser, diagnostic isolation, Multi readback and recall wiring')
