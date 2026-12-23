"""Source/lineage checks only: no JUCE/Windows or hardware simulation."""
import hashlib, pathlib, sys, zipfile
root=pathlib.Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
p=(root/'Source/MultiPanel.h').read_text()
d=(root/'Source/MultiDependencies.h').read_text()
state=(root/'Source/BridgeState.h').read_text()
assert 'ReadIntent::verify' in s and 'multiPanel.onVerify=' in s
verify=s.split('if(intent==ReadIntent::verify){',1)[1].split('auto target=',1)[0]
assert 'differences(saved,hardware)' in verify and 'multiLive.reset()' in verify
assert not any(t in verify for t in ['sendMidi(', 'multiLive.arm(', 'replaceMulti(', 'mergeMixer('])
assert 'else if(multiLive.active()||multiDeadline){disconnectMulti();' in s
assert 'withMultiAuthority(multiEpoch' in s and 'midiEpoch()!=epoch' in s
assert 'multiPanel.setBackup(processor.readMultiBackup())' in s
assert 'pf.raw,pf.active,mu.raw,mu.active,multiBackup' in s
assert 'state->multiBackup' in s
assert 'multiBackupHeader' in state and 'validArchive(backup)' in state
deps=s.split('void showMultiDependencies(){',1)[1].split('void requestPerformance(',1)[0]
assert 'dependencies::importBackup' in deps and 'dependencies::report' in deps
assert not any(t in deps for t in ['sendMidi(', 'queueSysEx(', 'transmit(', 'selectProgram(', 'multiLive.arm('])
assert 'passHostMessage(routingMode.load(),managedMidi(),multiRouting.load()' in s
assert 'verify.setBounds(second.removeFromRight' in p and 'dependencies.setBounds(second.removeFromRight' in p
assert 'bodyHeight=694' in p
assert max([195+100+198+145+162+105,124+118+480]) <= 1120-28-4-8-6-16
print('PASS verification is read-only, recall epoch, explicit Song confirmation, backup actions/state, channel pass-through and row geometry wiring')
if len(sys.argv)>1:
    f=pathlib.Path(sys.argv[1])
    assert hashlib.sha256(f.read_bytes()).hexdigest()=='92727479728c9c719591595c2b08e058f818d9d868e139ed0327aacd0ba9fa8f'
    allowed={'BUILD.md','CMakeLists.txt','Source/BridgeState.h','Source/MidiRouting.h','Source/Multi.h','Source/MultiPanel.h','Source/Plugin.cpp',
       'Tests/MultiTests.cpp','Tests/RoutingTests.cpp','Tests/check_hardware_follow_ui.py','Tests/check_v055_ui.py','Tests/check_v057.py','Tests/check_v059.py','Tests/check_v063.py','Tests/run_portable.py'}
    with zipfile.ZipFile(f) as z:
        changed=set()
        for n in z.namelist():
            if n.endswith('/'): continue
            assert (root/n).is_file(),n
            if (root/n).read_bytes()!=z.read(n): changed.add(n)
        assert changed==allowed,changed
        old=z.read('Source/Plugin.cpp').decode()
        def section(src,a,b):return src.split(a,1)[1].split(b,1)[0]
        for a,b in [
           ('void prepareStandaloneWindow(){','void fitWings('),
           ('void fitWings(','void showSamplePage('),
           ('void layoutWorkspace(bool wingsOnly){','void resized() override{'),
           ('bool sendMidi(', 'void startSds('),
           ('void requestPerformance(', 'void showHardwareBrowser('),
           ('void requestCurrentVoice(', 'bool chooseEffectType('),
           ('void transmit(){','void timerCallback()')]:
            assert section(old,a,b)==section(s,a,b),a
        # Main paint/resized/layout bodies follow the constructor. Exact bytes.
        assert old.rsplit('void paint(juce::Graphics& g) override {',1)[1]==s.rsplit('void paint(juce::Graphics& g) override {',1)[1]
        assert z.read('Source/BridgeSafety.h')==(root/'Source/BridgeSafety.h').read_bytes()
        assert z.read('Bridge/NativeBridge.cpp')==(root/'Bridge/NativeBridge.cpp').read_bytes()
        assert z.read('Source/WorkspaceLayout.h')==(root/'Source/WorkspaceLayout.h').read_bytes()
    print('PASS exact v0.63 parent SHA-256 and enumerated changes; no-flash renderer/layout, Voice/Performance TX and native bridge untouched')
