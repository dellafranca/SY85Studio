"""Check exact v0.79 ancestry and limited opt-in navigation wiring."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
def between(src,a,b):
    i=src.index(a)
    return src[i:src.index(b,i)]
choice=between(s,' void chooseSongTarget(', ' void confirmSongTarget(')
assert 'browseMayReplace(' in choice and 'disconnectMulti();multiPanel.selectSong(song);' in choice
assert 'if(testRemoteSongSelection)' in choice and 'songNavigation.begin(song,nowMs())' in choice
assert 'songModeSequence.manual(nowMs())' in choice
assert 'remoteBrowseInProgress=true' in choice
assert 'bool testRemoteSongSelection=false' in s
assert 'choice==12&&wasMulti&&safe->canProbeSongSetup()' in s
sender=between(s,' bool sendNavigation(', ' void chooseSongTarget(')
assert 'processor.withMultiAuthority(songModeEpoch' in sender and 'songsetup::request()' in sender and 'remoteSongStep' in sender
assert 'key!=0&&key!=13&&key!=32&&key!=33' in sender
tick=between(s,' void tickSongOperations(', ' // Explicit, non-selecting')
assert 'songNavigation.tick' in tick and 'songNavigation.result()' in tick and 'testRemoteSongSelection=false' in tick
assert 'processor.readMulti().raw==browseExpected' in tick and 'ReadIntent::browse' in tick
rx=between(s,'  if(remoteBrowseInProgress){\n   if(sy85::multi::parameter', '  if(setupProbeDeadline){')
assert 'songNavigation.receive' in rx and 'songsetup::selected(raw)' in rx
for term in ('multiLive.arm','replaceMulti','sendMidi','selectSong','setToggleState'):
    assert term not in rx,term
offline=between(s,'   if(intent==ReadIntent::browse){','   if(intent==ReadIntent::verify){')
assert 'multiLive.reset()' in offline and 'processor.replaceMulti(hardware)' in offline and 'multiLive.arm' not in offline
print('PASS session-only opt-in; exact remote key scope; bounded selection readback; offline mixer and unchanged confirmation authority')
if len(sys.argv)>1:
    parent=Path(sys.argv[1])
    assert hashlib.sha256(parent.read_bytes()).hexdigest()=='c88d4ab7662425704c22f456a9d795f09aba687a06c3710492fc971e9da1428c'
    with zipfile.ZipFile(parent) as z:
        old_files={n for n in z.namelist() if not n.endswith('/')}
        current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        changed={n for n in old_files if (root/n).read_bytes()!=z.read(n)}
        assert old_files<=current
        assert changed=={'BUILD.md','CMakeLists.txt','Source/Codec.h','Source/BridgeSafety.h','Source/SongSetupProbe.h','Source/Plugin.cpp','Tests/BridgeSafetyTests.cpp','Tests/run_portable.py'},changed
        assert current-old_files=={'Source/SongNavigation.h','Tests/SongNavigationTests.cpp','Tests/check_v080.py','V080.md','V080-tests.txt'},current-old_files
        old=z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
        for a,b in [(' bool selectHardwareProgram(', ' void followHardwareSelection('),
                    (' void switchMode(', ' bool libraryBusy()'),
                    (' void showHardwareBrowser(', ' void showLibrarian('),
                    (' void getStateInformation(', 'class Editor final'),
                    (' bool multiAuthority()', ' void receiveMulti(')]:
            assert between(s,a,b)==between(old,a,b),a
        for n in ['Source/Multi.h','Source/MultiPanel.h','Source/HardwareBrowser.h','Source/PerformancePanel.h','Source/WindowsWingPaint.h','Source/StandaloneWing.h','Source/WorkspaceLayout.h','Source/SessionVoice.h','Source/EffectsWire.h','Source/SongCatalog.h']:
            assert (root/n).read_bytes()==z.read(n),n
        oldgate=z.read('Source/BridgeSafety.h').decode().replace('\r\n','\n')
        assert (root/'Source/BridgeSafety.h').read_text().replace('||same(remoteSongStep(true,true,device))||same(remoteSongStep(true,false,device))||same(remoteSongStep(false,true,device))||same(remoteSongStep(false,false,device))','')==oldgate
    print('PASS exact v0.79 parent; no changes to mixer codecs, read/arm gate, project state, prior modes or no-flash renderer')
