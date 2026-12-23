"""v0.55 source/lineage integration guard (not a JUCE runtime test).
Usage: python3 Tests/check_v055_ui.py [path/to/SY85Studio_v0.54.zip]
"""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
source=(root/'Source/Plugin.cpp').read_text()
browser=(root/'Source/HardwareBrowser.h').read_text()
def section(start,end):
    return source.split(start,1)[1].split(end,1)[0]
# Wing toggles request width changes. Mode tabs remain passive.
collapse=section('void showHardwareBrowser(bool visible){','void showLibrarian(bool visible){')
assert 'processor.workspace.browser=visible' in collapse
assert 'performancePanel.setVisible' not in collapse
assert 'setSize' not in collapse and 'sendMidi' not in collapse
mode=section('void setPerformanceView(bool visible','void disconnectMulti(' if 'void disconnectMulti(' in source else 'void requestPerformance(')
assert 'performancePanel.setVisible(visible);' in mode
assert 'showHardwareBrowser(false)' not in source
assert 'sendMidi' not in mode and 'setSize' not in mode
assert 'editorViewport.setScrollBarsShown(true,false)' in source
assert 'diagnosticViewport.setViewedComponent(&diagnosticBody,false)' in source
assert 'diagnosticBody.addAndMakeVisible(c)' in source
assert 'scrollBody.addChildComponent(c)' in source
assert 'performanceButton.setBounds(mode.removeFromLeft(112)' in source
assert source.count('setSize(sy85::ui::scaledWidth(opening.total(),p.workspace.width),initialHeight)')==1
assert 'processor.workspace.diagnostics=showLog' in source
assert 'processor.workspace.browserWidth=std::clamp' in source
assert 'processor.workspace.diagnosticsWidth=std::clamp' in source
assert 'showLog&&!logPaused&&logNeedsRebuild' in source
assert 'logChars>100000||logHistory.size()>2000' in source
assert 'if(getWidth()<520)' in browser and 'list.setRowHeight(36)' in browser
assert 'modeStatus.setVisible(native)' in source
menu=section('void showPatchActions(){','bool viewportReady')
assert 'menu.addItem(2,send.getButtonText()' in menu
assert 'openedRevision' in menu and 'openedPerformance' in menu
assert 'b->isEnabled()&&b->onClick)b->onClick()' in menu
assert 'sendMidi' not in menu
assert 'if(libraryBusy()||slotUnconfirmed)return;if(showPerformance){transmitPerformance();return;}' in source
print('PASS: independent scroll, fixed instrument, passive tabs and panels, compact browser, bounded diagnostic history, guarded explicit send menu')
if len(sys.argv)>1:
    archive=Path(sys.argv[1])
    permitted={'Source/Plugin.cpp','Source/HardwareBrowser.h','CMakeLists.txt','Tests/run_portable.py'}
    with zipfile.ZipFile(archive) as z:
        changed=[]
        for f in z.infolist():
            if f.is_dir(): continue
            p=root/f.filename
            assert p.is_file(),f.filename
            if p.read_bytes()!=z.read(f):
                assert f.filename in permitted,f.filename
                changed.append(f.filename)
        before=z.read('Source/Plugin.cpp').decode().split('class Editor final')[0]
        after=source.split('class Editor final')[0]
        after=after.replace('#include "WorkspaceLayout.h"\n#include <deque>\n','').replace(' sy85::ui::WorkspacePreferences workspace; // message-thread UI only, independent per processor\n','')
        assert before==after,'Processor audio, state, transmission or MIDI logic changed'
        # Check critical editor transaction methods unchanged across layout redesign.
        old=z.read('Source/Plugin.cpp').decode()
        for start,end in [('bool sendMidi(', 'void startSds('),('void requestPerformance(', 'void showHardwareBrowser('),
                          ('void requestCurrentVoice(', 'bool chooseEffectType('),('bool selectHardwareProgram(', 'bool loadLibraryPatch('),
                          ('void transmit(){','void timerCallback()')]:
            assert old.split(start,1)[1].split(end,1)[0]==source.split(start,1)[1].split(end,1)[0],start
    print('PASS: all v0.54 files preserved except enumerated UI/build/test changes:',', '.join(sorted(changed)))
    print('Baseline SHA256:',hashlib.sha256(archive.read_bytes()).hexdigest())
