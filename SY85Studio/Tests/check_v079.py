"""Verify v0.79 scope and safe offline Song browse against the exact v0.78 ZIP."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
def between(src,a,b):
    i=src.index(a)
    return src[i:src.index(b,i)]
choice=between(s,' void chooseSongTarget(', ' void confirmSongTarget(')
assert 'browseMayReplace(' in choice and 'disconnectMulti();multiPanel.selectSong(song);' in choice
assert 'songModeSequence.manual(nowMs())' in choice and 'pendingBrowseSong=song' in choice
assert 'sendMidi(' not in choice and 'queueProgram(' not in choice
confirm=between(s,' void confirmSongTarget(', ' bool canProbeSongSetup(')
assert 'browseMayReplace' in confirm and 'ReadIntent::receive' in confirm and 'confirmedSong()' in confirm
offline=between(s,'   if(intent==ReadIntent::browse){','   if(intent==ReadIntent::verify){')
assert 'multiLive.reset()' in offline and 'saved==browseExpected' in offline and 'processor.replaceMulti(hardware)' in offline
assert 'multiLive.arm' not in offline and 'sendMidi(' not in offline
probe=between(s,' void startSongSetupProbe(', ' void startSongScan(')
assert 'if(!canProbeSongSetup())return;' in probe and 'sy85::songsetup::request()' in probe
rx=between(s,'  if(setupProbeDeadline){\n   if(nowMs()','  if(songCatalog.active()){')
assert 'songsetup::candidate' in rx and 'diagnostic only' in rx and 'return;' in rx
for term in ('multiLive.arm','replaceMulti','sendMidi','selectSong','setToggleState'):
    assert term not in rx, term
assert 'sy85::multi::readIntentAuthority' in s
print('PASS browser mode entry and offline-only mixer loading, manual confirmation gate, read-only SS evidence')
if len(sys.argv)>1:
    parent=Path(sys.argv[1])
    assert hashlib.sha256(parent.read_bytes()).hexdigest()=='fdd7887ea93d50193e93a57c866d4d92e6faa8b3a832b6b261a44b8c2caf4d36'
    with zipfile.ZipFile(parent) as z:
        old_files={n for n in z.namelist() if not n.endswith('/')}
        current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        changed={n for n in old_files if (root/n).read_bytes()!=z.read(n)}
        assert old_files<=current
        assert changed=={'BUILD.md','CMakeLists.txt','Source/Multi.h','Source/BridgeSafety.h','Source/HardwareBrowser.h','Source/MultiPanel.h','Source/Plugin.cpp','Tests/MultiTests.cpp','Tests/BridgeSafetyTests.cpp'},changed
        assert current-old_files=={'Source/SongSetupProbe.h','Tests/check_v079.py','V079.md','V079-tests.txt'},current-old_files
        old=z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
        for a,b in [(' bool selectHardwareProgram(', ' void followHardwareSelection('),
                    (' void switchMode(', ' bool libraryBusy()'),
                    (' void showHardwareBrowser(', ' void showLibrarian('),
                    (' void getStateInformation(', 'class Editor final')]:
            assert between(s,a,b)==between(old,a,b),a
        for n in ['Source/PerformancePanel.h','Source/WindowsWingPaint.h','Source/StandaloneWing.h','Source/WorkspaceLayout.h','Source/SessionVoice.h','Source/EffectsWire.h','Source/Codec.h','Source/SongCatalog.h']:
            assert (root/n).read_bytes()==z.read(n),n
        oldmulti=z.read('Source/Multi.h').decode().replace('\r\n','\n')
        multi=(root/'Source/Multi.h').read_text()
        assert multi.replace('receive,apply,verify,browse','receive,apply,verify').replace(between(multi,'// Browser fetches', 'inline bool parameter('),'')==oldmulti
        oldgate=z.read('Source/BridgeSafety.h').decode().replace('\r\n','\n')
        assert (root/'Source/BridgeSafety.h').read_text().replace('#include "SongSetupProbe.h"\n','').replace('||same(songsetup::request(device))','')==oldgate
    print('PASS exact v0.78 parent; unchanged mixer codecs, state, renderer, existing remote packets; only exact SS request added to transmit allowlist')
