"""Verify startup wiring, assets and exact v0.70 lineage without JUCE."""
import hashlib
from pathlib import Path
import sys
import wave
import zipfile
root=Path(__file__).resolve().parents[1]
src=(root/'Source/Plugin.cpp').read_text()
player=(root/'Source/StartupMotif.h').read_text()
cmake=(root/'CMakeLists.txt').read_text()
asset=root/'Assets/audio/startup_motif.wav'
assert hashlib.sha256(asset.read_bytes()).hexdigest()=='c13e88efe5297708dcf29e28b6cbc6796c76db6152b3c3492febc5fa72f81921'
with wave.open(str(asset),'rb') as wav:
 assert (wav.getframerate(),wav.getnchannels(),wav.getsampwidth(),wav.getnframes())==(48000,2,2,74400)
assert 'Assets/audio/startup_motif.wav)' in cmake
assert 'if(standalone())startupPlayer.prepare(true,rate,' in src
assert 'void mixStartup(juce::AudioBuffer<float>& audio)noexcept{\n  if(!standalone())return;' in src
assert src.count('mixStartup(audio);')==2
assert 'getTotalNumOutputChannels()' in src
assert 'if(!startupSound)startupPlayer.cancel();' in src
assert 'if(!enabled)startupPlayer.cancel();' in src
assert 'if(!standalone())return false;\n  startupSound=enabled;' in src
assert 'file.replaceWithText(enabled?"on\\n":"off\\n")' in src
assert 'menu.addItem(10,"Startup sound",true,processor.startupSoundEnabled());' in src
assert 'if(choice==10&&safe->processor.standalone())' in src
assert 'consumed||expired()||cancelled.load' in player
assert 'std::clamp(motif,-.16f,.16f)*(1.0f-std::abs(input))' in player
def between(s,a,b):return s.split(a,1)[1].split(b,1)[0]
assert 'void releaseResources() override {startupPlayer.release();' in src
print('PASS embedded original PCM, standalone-only playback, persistent off switch, no-replay and audio-return guard wiring')
if len(sys.argv)>1:
 parent=Path(sys.argv[1])
 assert hashlib.sha256(parent.read_bytes()).hexdigest()=='15029ac2c3f01fcc378e732595c662a0898387d087926684fff6a027d08c9606'
 with zipfile.ZipFile(parent) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  expected={'BUILD.md','CMakeLists.txt','Source/Plugin.cpp','Tests/run_portable.py'}
  assert changed==expected,changed
  current={str(p.relative_to(root)) for p in root.rglob('*') if p.is_file() and '__pycache__' not in p.parts}
  extras={'Assets/audio/generate_startup.py','Assets/audio/startup_motif.wav','Source/StartupMotif.h','Tests/StartupMotifTests.cpp','Tests/check_v071.py','V071.md','V071-tests.txt'}
  assert current-set(z.namelist())==extras,current-set(z.namelist())
  old=z.read('Source/Plugin.cpp').decode()
  # All MIDI/audio routing code remains byte-identical after removing the
  # two output-only mix calls. Host state and all UI/layout are unchanged.
  restored=src.replace('#include "StartupMotif.h"\n#include <SY85PanelAssets.h>\n','')
  start=' // Standalone launch audio is independent of patch state, MIDI and audition.\n'
  restored=restored.replace(start+between(restored,start,' std::unique_ptr<sy85::Audition> audition;'),'')
  start=' bool startupSoundEnabled()const{return standalone()&&startupSound;}\n'
  restored=restored.replace(start+between(restored,start,' uint64_t midiEpoch()'),'')
  restored=restored.replace('  loadStartupSound();\n','')
  restored=restored.replace(between(restored,' void prepareToPlay(double rate,int) override {','juce::ScopedLock guard(sessionLock);auditionRate=0;'),between(old,' void prepareToPlay(double rate,int) override {','juce::ScopedLock guard(sessionLock);auditionRate=0;'))
  restored=restored.replace('mixStartup(audio);return;}','return;}').replace('\n  mixStartup(audio);\n','\n')
  start='  if(processor.standalone()){\n   menu.addSeparator();menu.addSectionHeader("Standalone");'
  restored=restored.replace(start+between(restored,start,'  const bool wasPerformance='),'')
  start='   if(choice==10&&safe->processor.standalone()){'
  restored=restored.replace(start+between(restored,start,'   if(choice==5||choice==8||choice==9)'),'')
  restored=restored.replace('versionLabel.setText("0.71"','versionLabel.setText("0.70"')
  assert restored==old
 print('PASS exact v0.70 lineage; all MIDI/SysEx, hardware editing, recall, panel geometry and PCM audition paths unchanged apart from startup audio mix')
