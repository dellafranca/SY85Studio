"""Source-level integration checks; not a substitute for running JUCE."""
from pathlib import Path
import sys
import zipfile
root = Path(__file__).resolve().parents[1]
s = (root / "Source/Plugin.cpp").read_text()
def section(start, end):
    return s.split(start, 1)[1].split(end, 1)[0]
def ordered(t, *snippets):
    pos = -1
    for snippet in snippets:
        pos = t.index(snippet, pos + 1)
select = section("bool selectHardwareProgram(", "bool loadLibraryPatch(")
ordered(select, "processor.disarmAutomation(true)", "slotUnconfirmed=true",
        "loadParameter()", "selectProgram(p)", "slotReadDue=nowMs()+350")
auto = section("if(slotReadDue&&nowMs()>=slotReadDue)", "if(sds){try{sds->tick")
ordered(auto, "slotReadDue=0", "requestCurrentVoice()")
rx = section("const bool matched=(!slotRead||(slots.pending&&!slots.pending->performance&&slots.epoch==processor.midiEpoch()))&&sy85::matchesVoiceReadback", "append(juce::String::toHexString(m.getRawData()")
ordered(rx, "if((slotUnconfirmed||voiceDeadline)&&!matched)", "continue;",
        "remember()", "if(matched)", "voiceDeadline=0;slotUnconfirmed=false",
        "processor.markHardwareReady", "loadParameter()")
sync = section("void syncPanel()", "void loadPage()")
assert "sliders[j].setEnabled(voiceControlsReady()" in sync
assert "envelope.setEnabled(voiceControlsReady())" in sync
assert "compare.setEnabled(voiceControlsReady()" in sync
assert "if(!voiceControlsReady()" in section("void commit(", "void flushDirectEdit()")
assert "!voiceControlsReady()" in section("bool beginGraphEdit(", "void endGraphEdit(")
assert "!slotUnconfirmed" in section("bool voiceControlsReady()", "void syncPanel()")
assert "disarmAutomation(true)" in section("void requestCurrentVoice()", "bool chooseEffectType(")
print("Automatic select -> request -> validate -> arm -> refresh order; same readiness gate for CS/EG/restore.")
if len(sys.argv) > 1:
    permitted = {"Source/Plugin.cpp", "CMakeLists.txt", "Tests/run_portable.py"}
    with zipfile.ZipFile(sys.argv[1]) as z:
        for n in z.namelist():
            p = root / n
            assert p.is_file(), n
            if n not in permitted:
                assert p.read_bytes() == z.read(n), n
        old = z.read("Source/Plugin.cpp").decode()
        assert s.split("class Editor final")[0].replace('#include "VoiceReadback.h"\n', '') == old.split("class Editor final")[0]
    print("v0.41 processor, audio/MIDI bridge, safety allowlist, fonts and nonchanged targets preserved byte-for-byte.")
