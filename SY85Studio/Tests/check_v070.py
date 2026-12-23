"""Exact parent and Performance dropdown no-normalisation source checks."""
from pathlib import Path
import hashlib, sys, zipfile
root=Path(__file__).resolve().parents[1]
panel=(root/'Source/PerformancePanel.h').read_text()
names=(root/'Source/PerformanceVoiceNames.h').read_text()
plugin=(root/'Source/Plugin.cpp').read_text()
assert 'for(int n=1;n<=4;++n)banks[l].addItem("Internal "+juce::String(n),n);' in panel
assert 'banks[l].addItem("Bank "' not in panel
assert 'if(ok&&bank<0)banks[l].addItem("Unmapped "' in panel
assert 'banks[l].setSelectedId(pf::displayedBankId(snapshot,l),juce::dontSendNotification)' in panel
assert 'auto selected=pf::selectDisplayedBank(snapshot,l,id);if(selected!=snapshot)accept(std::move(selected));' in panel
assert 'if(id==displayedBankId(raw,layer))return Bytes(raw.begin(),raw.end());' in names
assert 'return selectInternalBank(raw,layer,id);' in names
assert 'hardware mapping is unverified' in panel
assert 'banks[l].setEnabled(assignable&&pf::layerUiEditable(snapshot,l,busy))' in panel
assert 'pf::selectReferencedSlot(snapshot,l,programs[l].getSelectedId()-1)' in panel
assert 'if(referenceEdit)live=false;' in panel
print('PASS consistent Internal 1–4 labels, unresolved bank protection, same-bank no-op, disabled layer and staged alias guards')
if len(sys.argv)>1:
 parent=Path(sys.argv[1])
 assert hashlib.sha256(parent.read_bytes()).hexdigest()=='42ebcb2cde13dc166e851018df6a50bd86ebfdbc97581b06aeef23805c3ce628'
 with zipfile.ZipFile(parent) as z:
  changed={n for n in z.namelist() if not n.endswith('/') and (root/n).read_bytes()!=z.read(n)}
  expected={'BUILD.md','CMakeLists.txt','Source/Plugin.cpp','Source/PerformancePanel.h','Source/PerformanceVoiceNames.h','Tests/PerformanceTests.cpp'}
  assert changed==expected,changed
  old=z.read('Source/Plugin.cpp').decode()
  assert old.replace('versionLabel.setText("0.69"','versionLabel.setText("0.70"')==plugin
  current={str(p.relative_to(root)) for p in root.rglob('*') if p.is_file() and '__pycache__' not in p.parts}
  assert current-set(z.namelist())=={'Tests/check_v070.py','V070.md','V070-tests.txt'},current-set(z.namelist())
 print('PASS exact v0.69 parent; docking, renderer, codec, transport, Multi, processor and persistence unchanged')
