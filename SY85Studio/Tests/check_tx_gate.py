"""Source integration guard; does not substitute for a JUCE runtime test."""
from pathlib import Path
s=(Path(__file__).resolve().parents[1]/'Source/Plugin.cpp').read_text()
body=s.split('bool sendMidi(const juce::MidiMessage& m){',1)[1].split('\n }',1)[0]
gate=body.index('if(!sy85::allowedBridgeTx(')
for route in ('if(bridgeReady())','if(output)','if(processor.managedMidi())'):
    assert gate < body.index(route), route
queue=s.split('bool queueSysEx(const juce::MidiMessage& m){',1)[1].split('\n',1)[0]
assert queue.index('if(!sy85::allowedBridgeTx(')<queue.index('outgoingSysEx.addEvent')
print('PASS: shared SysEx gate precedes all editor transport branches and managed queue insertion')
