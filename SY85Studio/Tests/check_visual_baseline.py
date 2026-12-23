"""Verify functional paths against the exact v0.46 source archive.
Usage: python Tests/check_visual_baseline.py PATH_TO_V046.zip
"""
from pathlib import Path
import hashlib,re,sys,zipfile
root=Path(__file__).resolve().parents[1]
allowed={"CMakeLists.txt","Source/PanelTheme.h","Source/StudioLook.h","Source/Plugin.cpp",
         "Source/PerformancePanel.h","Source/EffectsPanel.h","Source/HardwareBrowser.h",
         "Source/EditorLayout.h","Tests/EditorLayoutTests.cpp","Tests/render_panel_preview.py",
         "Tests/check_brand_assets.py","Tests/run_portable.py"}
with zipfile.ZipFile(sys.argv[1]) as z:
    changed=[]
    for info in z.infolist():
        if info.is_dir(): continue
        p=root/info.filename
        assert p.is_file(),info.filename
        if p.read_bytes()!=z.read(info):
            assert info.filename in allowed,info.filename
            changed.append(info.filename)
    def prior(name):return z.read(name).decode()
    def now(name):return (root/name).read_text()
    # The complete processor and editor methods up to the constructor are unchanged.
    def prefix(s):return s.split(" Editor(Processor& p)",1)[0]
    name="Source/Plugin.cpp";s=now(name);base=prior(name)
    assert prefix(s)==prefix(base)
    def constructor(s):return s.split(" Editor(Processor& p)",1)[1].split(" void paint(juce::Graphics& g) override {",1)[0]
    normalized=(constructor(s).replace('versionLabel.setText("0.47"','versionLabel.setText("0.46"')
      .replace('labels[j].setFont(StudioLook::panelFont(15.5f','labels[j].setFont(StudioLook::panelFont(15.0f')
      .replace('sectionButtons[i].getProperties().set("sy85KeyKind",4)','sectionButtons[i].getProperties().set("sy85KeyKind",1)')
      .replace('\n send.getProperties().set("sy85KeyKind",3);',''))
    assert normalized==constructor(base),"Constructor/destructor callbacks changed"
    for name in ("Source/PerformancePanel.h","Source/EffectsPanel.h","Source/HardwareBrowser.h"):
        before=prior(name).split(" void paint(juce::Graphics& g)override",1)[0]
        after=now(name).split(" void paint(juce::Graphics& g)override",1)[0]
        if "PerformancePanel" in name:
            after=(after.replace('#include "EditorLayout.h"\n','').replace('\n std::array<juce::Rectangle<int>,4> layerStrips;\n juce::Rectangle<int> commonStrip;','')
             .replace('headings[l].setJustificationType(juce::Justification::centred);','').replace('\n  repaint();',''))
        if "HardwareBrowser" in name:
            after=(after.replace('  search.setTextToShowWhenEmpty(performance?"Search Performances, categories or slots":"Search voices, categories, waveforms or slots",StudioLook::muted());\n','')
             .replace('list.setRowHeight(29);load.getProperties().set("sy85KeyKind",2);','list.setRowHeight(27);'))
        assert after==before,name+" functional methods changed"
    assert now("CMakeLists.txt").replace("VERSION 0.47.0","VERSION 0.46.0")==prior("CMakeLists.txt")
    print("Changed prior files:",", ".join(sorted(changed)))
    print("v0.46 processor, editor transport, callbacks, bridge, state, production assets and wire mappings preserved.")
print("Baseline SHA256:",hashlib.sha256(Path(sys.argv[1]).read_bytes()).hexdigest())
