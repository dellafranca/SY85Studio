from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
p=(root/'Source/MultiPanel.h').read_text()
assert 'VERSION 0.83.0' in (root/'CMakeLists.txt').read_text()
assert 'if(autoSongScanPending&&canProbeSongSetup()){startSongScan();return;}' in s
assert 'browsePreserveLocal=!safe;' in s
assert 'verifiedBrowseSong==multiSong&&songModeEpoch==multiEpoch' in s
assert 'if(readbackMatched&&multiLive.arm(hardware))' in s
assert 'songMatches.setToggleState(true,juce::dontSendNotification)' in p
assert s.index('if(!unchanged||!processor.replaceMulti(hardware))') < s.index('if(readbackMatched&&multiLive.arm(hardware))')
assert 'disconnectMulti();readMixer.clear();multiPanel.setBackup' in s
print('PASS v0.83 static wiring: verified readback, clean replacement, silent confirmation, recall protection, catalogue scheduling')
