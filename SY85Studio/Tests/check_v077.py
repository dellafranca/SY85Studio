"""Inspect UI integration and prove exact v0.76 source lineage."""
from pathlib import Path
import hashlib, sys, zipfile
root = Path(__file__).resolve().parents[1]
s = (root / 'Source/Plugin.cpp').read_text()
browser = (root / 'Source/HardwareBrowser.h').read_text()
assert 'headerButtonSlotWidth(heading.getWidth()+headerIdentityWidth,sampleTools.isVisible())' in s
assert 'centreHeaderNav(heading.getWidth(),slotWidth)' in s
assert s.count('actionRow(heading.removeFromRight(slotWidth))') == 3
assert 'auto mode=heading.removeFromLeft(3*slotWidth)' in s
assert 'slot.withTrimmedTop(headerModeLabelHeight).reduced(2,1)' in s
assert 'modeRecallTarget(slots,perf,empty,clean,hardwareBrowser.receiveChannel(),!processor.isNative()&&hasInput()&&hasOutput()&&seenMidiEpoch==processor.midiEpoch())' in s
assert 'if(selectHardwareProgram(*slot))' in s
assert 'hardwareBrowser.followSelection(*slot)' in s
key = s[s.index(' bool keyPressed('):s.index(' bool libraryBusy() const')]
for guard in ['!processor.standalone()', 'showMulti', 'showLibrary', 'showSamples', 'processor.isNative()', 'libraryBusy()', 'hasOutgoingMidi()', 'hasPendingUiCommands()', '!hasInput()', '!hasOutput()', '!mods.isAltDown()', 'isShiftDown()', 'isCtrlDown()', 'isCommandDown()', 'juce::TextEditor', 'juce::ComboBox', 'juce::Slider', 'if(!belongs)return false', 'hardwareBrowser.navigateShortcut']:
    assert guard in key, guard
assert 'step(delta);return true;' in browser
assert 'if(processor.standalone()){\n  setWantsKeyboardFocus(true);addKeyListener(this)' in s
assert 'browserWing.removeKeyListener(this);diagnosticWing.removeKeyListener(this)' in s
print('PASS uniform header bounds, guarded mode recall and standalone keyboard path')
if len(sys.argv) > 1:
    p = Path(sys.argv[1])
    assert hashlib.sha256(p.read_bytes()).hexdigest() == '0d6962c6c60ef2a5487c40b1a90758c6a9ef2af133b2fcac3345b9d25070aa6b'
    with zipfile.ZipFile(p) as z:
        old_files = {n for n in z.namelist() if not n.endswith('/')}
        current = {str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        assert old_files <= current
        changed = {n for n in old_files if (root / n).read_bytes() != z.read(n)}
        assert changed == {'BUILD.md','CMakeLists.txt','Source/EditorLayout.h','Source/HardwareBrowser.h','Source/Monitor.h','Source/PerformancePanel.h','Source/Plugin.cpp','Tests/AuditionMonitorTests.cpp','Tests/EditorLayoutTests.cpp'}, changed
        assert current - old_files == {'Tests/check_v077.py','V077.md','V077-tests.txt'}, current - old_files
        old = z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
        assert s[:s.index('class Editor final')] == old[:old.index('class Editor final')]
        def between(src, a, b):
            i = src.index(a)
            return src[i:src.index(b, i)]
        for a, b in [(' bool selectHardwareProgram(', ' void followHardwareSelection('), (' void setPerformanceView(', ' void refreshMulti(')]:
            assert between(s,a,b) == between(old,a,b), a
        old_browser=z.read('Source/HardwareBrowser.h').decode().replace('\r\n','\n')
        assert between(browser,' void step(', ' void update()') == between(old_browser,' void step(', ' void update()')
        assert between(browser,' void loadCurrent(', ' void step(') == between(old_browser,' void loadCurrent(', ' void step(')
    print('PASS exact v0.76 parent; processor, mixer, transport, persistence, effects, rendering peers and browser MIDI path retained')
