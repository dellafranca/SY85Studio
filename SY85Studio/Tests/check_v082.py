from pathlib import Path
import zipfile,sys
root=Path(__file__).resolve().parents[1]
s=(root/'Source/Plugin.cpp').read_text()
choice=s.split(' void chooseSongTarget(',1)[1].split(' void confirmSongTarget(',1)[0]
tick=s.split(' void tickSongOperations(',1)[1].split(' // Explicit, non-selecting',1)[0]
assert 'browsePreserveLocal=!safe;' in choice
assert 'if(!safe)append(' in choice
assert 'if(automaticSongSelection)' in choice
assert 'Song selection requested' in choice and 'Song selection blocked' in choice
preserve=tick.split('if(browsePreserveLocal){',1)[1].split('verifiedBrowseSong=pendingBrowseSong;',1)[0]
assert 'pendingBrowseSong=-1' in preserve and 'return;' in preserve
assert 'requestMulti' not in preserve and 'replaceMulti' not in preserve
assert 'automaticSongSelection=false' not in tick
assert 'versionLabel.setText(JucePlugin_VersionString,' in s
assert 'VERSION 0.82.0' in (root/'CMakeLists.txt').read_text()
if len(sys.argv)>1:
 with zipfile.ZipFile(sys.argv[1]) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  assert changed=={'Source/Plugin.cpp','CMakeLists.txt','BUILD.md'},changed
print('PASS v0.82 source wiring: dirty mixer preservation, retry, version label, unchanged parent files')
