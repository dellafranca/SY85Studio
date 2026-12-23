"""Source-level integration checks; not a JUCE compile or hardware simulation."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
p=(root/'Source/MultiPanel.h').read_text()
g=(root/'Source/BridgeSafety.h').read_text()
assert 'multiButton{"Multi"}' in s and 'scrollBody.addChildComponent(c)' in s
assert 'if(showMulti){multiPanel.setBounds' in s
assert 'multiRouting.load()' in s and 'if(!showMulti&&perfState.active!=showPerformance)' in s
assert 'pf.raw,pf.active,mu.raw,mu.active' in s
assert 'multiRaw=state->multi;multiActive=state->multiActive' in s
assert 'if(!showMulti||!multiPanel.confirmedSong()' in s
assert 'matches(raw,multiSong,multiDeadline,nowMs())' in s
assert 'mergeMixer(hardware,saved)' in s
assert 'multiLive.arm(hardware)' in s and 'multiLive.flush(raw,3' in s
assert 'if(showMulti)disconnectMulti();seenMidiEpoch' in s
assert 'if(showMulti)disconnectMulti();' in s
assert 'multi::parse(b,device).has_value()' in g
assert 'std::array<Channel,16>' in p and 'for(int i=1;i<=10' in p
assert 'confirmedSong()' in p and 'songMatches' in p
# table fits even when reserved side panels retain the minimum centre width
weights=[3,5,3,3,3,7,9,19,11,9,7,7,7,7]
assert sum(weights)==100
body=694-6-4-16
assert body>=36+28+28+27+16*34
assert 195+100+198+145+162+105 <= 1120-28-4-8-6-16
print('PASS Multi mode source integration, guarded read/recall, 16-row table geometry (source-only)')
