"""Integration guard against accidentally replaying physical selections or editing stale snapshots.
Optional v0.50 archive verifies exact lineage and unchanged files."""
from pathlib import Path
import sys, zipfile, hashlib
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
follow=s.split('void followHardwareSelection(',1)[1].split('bool loadLibraryPatch(',1)[0]
assert 'processor.disarmAutomation(true)' in follow and 'processor.resetPerformanceProof()' in follow
assert 'slotUnconfirmed=true' in follow and 'voiceDeadline=performanceDeadline=0' in follow
assert 'readQuarantineUntil' in follow
assert 'setPerformanceView(p.performance)' in follow and 'hardwareBrowser.followSelection(p)' in follow
assert not any(x in follow for x in ('selectProgram(', 'queueProgram(', 'programMessages(', 'transmit(', 'transmitPerformance(', 'sendMidi('))
timer=s.split('void timerCallback() override',1)[1].split('void updateRoutingControls()',1)[0]
assert timer.index('hardwareFollow.input(')<timer.index('if(slotReadDue&&nowMs()>=slotReadDue)')
assert 'if(sy85::pf::performanceParameter(' in timer
assert 'if(!showPerformance||slotUnconfirmed||voiceDeadline||performanceDeadline||sdsActive())' in timer
assert 'if(!hardwareRead)scheduleExit' in timer
assert 'processor.rememberVoice(voice,!hardwareRead)' in s
assert 'strip.getWidth()' in s and 'col.getWidth()' in s and 'strip.logicalWidth' not in s and 'col.logicalWidth' not in s
assert ('if(!hardware.active()||performanceActive||multiActive||native.load()' in s or 'if(!hardware.active()||performanceActive||native.load()' in s)
browser=(root/'Source/HardwareBrowser.h').read_text().split('void followSelection(',1)[1].split('std::function<void()> onChannelChange',1)[0]
assert 'list.selectRow' in browser and 'loadCurrent' not in browser and 'onLoad' not in browser
print('PASS: RX selection never sends a program, readback after ordered RX, synced parameter gate, passive browser, no auto EXIT, LCD compile fix')
if len(sys.argv)>1:
    archive=Path(sys.argv[1])
    permitted={'Source/Plugin.cpp','Source/HardwareBrowser.h','Source/BridgeClient.h','Source/PanelLCD.h',
               'Tests/PerformanceLiveTests.cpp','Tests/EditorLayoutTests.cpp','Tests/render_panel_preview.py',
               'Tests/run_portable.py','Tests/check_voice_readback_ui.py','CMakeLists.txt'}
    with zipfile.ZipFile(archive) as z:
        changed=[]
        for info in z.infolist():
            if info.is_dir(): continue
            p=root/info.filename
            assert p.is_file(), info.filename
            if p.read_bytes()!=z.read(info):
                assert info.filename in permitted,info.filename
                changed.append(info.filename)
    print('PASS: recovered v0.50 files preserved except enumerated changes:', ', '.join(sorted(changed)))
    print('Baseline SHA256:',hashlib.sha256(archive.read_bytes()).hexdigest())
