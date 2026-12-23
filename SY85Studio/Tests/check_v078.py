"""Verify v0.78 scope, portable source lineage, and non-selecting read paths."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
browser=(root/'Source/HardwareBrowser.h').read_text()
def between(src,a,b):
    i=src.index(a)
    return src[i:src.index(b,i)]
choice=between(s,' void chooseSongTarget(', ' void startSongScan(')
assert 'disconnectMulti();multiPanel.selectSong(song);' in choice
assert 'sendMidi(' not in choice and 'queueProgram(' not in choice
scan=between(s,' void startSongScan(', ' // Explicit, non-selecting')
assert 'sy85::multi::request(*song)' in scan and 'songCatalog.sent' in scan
assert 'multiLive.active()' in scan and 'multiPanel.confirmedSong()' in scan
assert 'editMulti(' not in scan and 'replaceMulti(' not in scan and 'queueProgram(' not in scan
catalog=between(s,'  if(songCatalog.active()){\n   if(songCatalog.receive', '  if((multiLive.active()||multiDeadline)&&!multiAuthority())')
assert 'hardwareBrowser.setSongNames(songCatalog.entries())' in catalog and 'return;' in catalog
assert 'multiLive.arm' not in catalog and 'replaceMulti' not in catalog
assert 'songModeSequence.manual(nowMs())' in s and 'sy85::remoteSong(pressed)' in s
assert s.count('enterSongMode();')==1 and 'multiPanel.onEnterSong=[this]{enterSongMode();};' in s
assert 'processor.playTestNote(p+1,60,90)' in s and 'previewTrace.fetch_or(sy85::midiActivityBit(ch)' in s
assert 'hardwareBrowser.setSongScope(multiPanel.selectedSong());' in s
assert 'if(songScope){int i=selected();if(!busy' in browser
assert 'if(songScope||!isEnabled()' in browser
print('PASS read-only Song catalogue, explicit mode key, fixed-channel preview and local target selection wiring')
if len(sys.argv)>1:
    parent=Path(sys.argv[1]);assert hashlib.sha256(parent.read_bytes()).hexdigest()=='1fea73418ff8d1785bf1df91eba7713568c9bcd4408cf0b06cb67fb3d3d7b258'
    with zipfile.ZipFile(parent) as z:
        old_files={n for n in z.namelist() if not n.endswith('/')}
        current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        changed={n for n in old_files if (root/n).read_bytes()!=z.read(n)}
        assert old_files<=current
        assert changed=={'BUILD.md','CMakeLists.txt','Source/BridgeSafety.h','Source/Codec.h','Source/EditorLayout.h','Source/HardwareBrowser.h','Source/MultiPanel.h','Source/Plugin.cpp','Tests/BridgeSafetyTests.cpp','Tests/EditorLayoutTests.cpp','Tests/MultiTests.cpp','Tests/RemoteTests.cpp'},changed
        assert current-old_files=={'Source/SongCatalog.h','Tests/check_v078.py','V078.md','V078-tests.txt'},current-old_files
        old=z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
        for a,b in [(' void requestMulti(int song,bool apply)', ' void receiveMulti('),
                    (' bool selectHardwareProgram(', ' void followHardwareSelection('),
                    (' void switchMode(', ' bool libraryBusy()'),
                    (' void showHardwareBrowser(', ' void showLibrarian('),
                    (' void getStateInformation(', 'class Editor final')]:
            assert between(s,a,b)==between(old,a,b),a
        for n in ['Source/Multi.h','Source/PerformancePanel.h','Source/WindowsWingPaint.h','Source/StandaloneWing.h','Source/WorkspaceLayout.h','Source/SessionVoice.h','Source/EffectsWire.h']:
            assert (root/n).read_bytes()==z.read(n),n
        oldgate=z.read('Source/BridgeSafety.h').decode().replace('\r\n','\n')
        assert (root/'Source/BridgeSafety.h').read_text().replace('||same(remoteSong(false,device))||same(remoteSong(true,device))','')==oldgate
    print('PASS exact v0.77 parent, unchanged mixer codecs, project state, selection, effect and no-flash rendering paths; only exact SONG key added to TX gate')
