"""Verify exact v0.74 lineage and the narrow passive-activity/UI changes."""
from pathlib import Path
import hashlib, sys, zipfile
root = Path(__file__).resolve().parents[1]
s = (root/'Source/Plugin.cpp').read_text()
p = (root/'Source/PerformancePanel.h').read_text()
m = (root/'Source/MultiPanel.h').read_text()
assert 'withTrimmedTop(performanceHeaderControlTop).withHeight(performanceHeaderControlHeight)' in p
assert 'header.removeFromBottom(float(performanceHeaderRuleHeight))' in p
assert 'if(changed&midiActivityBit(p+1))repaint(activityRects[p]);' in m
assert 'multiPanel.updateActivity(activity,nowMs());' in s
assert 'if(observeMulti&&multiRouting.load())multiActivity.publish(activity);' in s
assert 'if(observeMulti&&vel>0)activity|=sy85::midiActivityBit(ch);' in s
assert 'if(!processor.managedMidi())processor.observeMultiMidi(m);' in s
print('PASS shared header geometry, per-lamp repaint, existing MIDI path, bounded observer and UI timer wiring')
if len(sys.argv)>1:
    parent=Path(sys.argv[1])
    assert hashlib.sha256(parent.read_bytes()).hexdigest()=='0212d2b0e7c7ccc27929c1756d700fdb25f9eb48ecd977f2d203c53065ec687a'
    with zipfile.ZipFile(parent) as z:
        old_files={n for n in z.namelist() if not n.endswith('/')}
        changed={n for n in old_files if (root/n).read_bytes()!=z.read(n)}
        assert changed=={'BUILD.md','CMakeLists.txt','Source/EditorLayout.h','Source/PerformancePanel.h','Source/MultiPanel.h','Source/Plugin.cpp','Tests/AuditionMonitorTests.cpp','Tests/EditorLayoutTests.cpp','Tests/run_portable.py'},changed
        current={str(f.relative_to(root)) for f in root.rglob('*') if f.is_file() and '__pycache__' not in f.parts}
        assert current-old_files=={'Source/MidiActivity.h','V075.md','V075-tests.txt','Tests/check_v075.py'},current-old_files
        # Remove every added activity observation to recover the exact
        # original Plugin source, including all SysEx/voice/multi gates.
        new=s
        replacements=[
          ('#include "MidiActivity.h"\n',''),
          ('\n sy85::MidiActivityMailbox multiActivity;',''),
          (''' // Only visual observation. No change to the MIDI path, route or gate.
 void observeMultiMidi(const juce::MidiMessage& m)noexcept{
  if(multiRouting.load()&&!native.load())multiActivity.publish(sy85::noteOnActivity({m.getRawData(),size_t(m.getRawDataSize())}));
 }
 uint32_t takeMultiActivity()noexcept{return multiActivity.take();}
''',''),
          ('uint32_t activity=0;const bool observeMulti=multiRouting.load();',''),
          ('})){filtered.addEvent(m,meta.samplePosition);if(observeMulti)activity|=sy85::noteOnActivity({m.getRawData(),size_t(m.getRawDataSize())});}}midi.swapWith(filtered);','}))filtered.addEvent(m,meta.samplePosition);}midi.swapWith(filtered);'),
          ('  if(observeMulti&&vel>0)activity|=sy85::midiActivityBit(ch);\n',''),
          ('if(observeMulti&&multiRouting.load())multiActivity.publish(activity);',''),
          ('''  // Managed input already counted on the audio output path; direct/bridge
  // readback notes are observed once here, even if the hardware is silent.
  if(!processor.managedMidi())processor.observeMultiMidi(m);
''',''),
          ('multiPanel.clearActivity();processor.takeMultiActivity();',''),
          ('  const auto activity=processor.takeMultiActivity();\n',''),
          ('   multiPanel.updateActivity(activity,nowMs());\n',''),
          ('versionLabel.setText("0.75"','versionLabel.setText("0.74"'),
        ]
        for a,b in replacements:
            assert a in new,a
            new=new.replace(a,b)
        assert new==z.read('Source/Plugin.cpp').decode().replace('\r\n','\n')
    print('PASS exact v0.74 parent; all MIDI routing, gates, mixer edits, persistence, audio engine, startup and renderer code unchanged except passive observation')
