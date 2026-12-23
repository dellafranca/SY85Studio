"""Reproducible font and source-boundary checks, using only Python stdlib."""
import hashlib, pathlib, struct, sys, zipfile, re
root=pathlib.Path(__file__).resolve().parents[1]
for name,family in [("panel_regular.ttf","Barlow Condensed"),("panel_bold.ttf","Barlow Condensed"),("panel_italic.ttf","Barlow Condensed"),("panel_digits.ttf","DM Mono")]:
    p=root/"Assets/fonts"/name; b=p.read_bytes()
    assert b[:4] in (b"\0\1\0\0",b"OTTO")
    num=struct.unpack_from(">H",b,4)[0]
    tables={}
    for n in range(num):
        tag,checksum,offset,length=struct.unpack_from(">4sIII",b,12+n*16)
        assert offset+length<=len(b)
        tables[tag]=(offset,length)
    assert {b"name",b"cmap",b"head",b"hhea"}.issubset(tables)
    offset,length=tables[b"name"]; version,count,storage=struct.unpack_from(">HHH",b,offset)
    names=[]
    for n in range(count):
        platform,enc,language,nid,nlen,noff=struct.unpack_from(">HHHHHH",b,offset+6+n*12)
        if nid in (1,4,16):
            raw=b[offset+storage+noff:offset+storage+noff+nlen]
            names.append(raw.decode("utf-16-be" if platform in (0,3) else "latin-1",errors="ignore"))
    assert any(family in v for v in names),(name,names)
    assert name in (root/"CMakeLists.txt").read_text()
    assert name.replace(".","_")+"Size" in (root/"Source/StudioLook.h").read_text()
    print(name, family, len(b), hashlib.sha256(b).hexdigest())
for name in ("Barlow-OFL.txt","DMMono-OFL.txt"):
    assert "SIL OPEN FONT LICENSE Version 1.1" in (root/"Assets/fonts"/name).read_text()
assert "juce_add_binary_data(SY85PanelAssets" in (root/"CMakeLists.txt").read_text()
print("Fonts and embedded target verified; no system font dependency for primary panel type.")
if len(sys.argv)>1:
    allow={"Source/EditorLayout.h","Source/PanelLCD.h","Source/InstrumentLCD.h","Source/StudioLook.h","Source/Plugin.cpp","Source/HardwareBrowser.h","Source/LibrarianPanel.h","Source/WaveformBrowser.h","Source/PerformancePanel.h","Source/EffectsPanel.h","Source/EnvelopeGraph.h","CMakeLists.txt","Tests/EditorLayoutTests.cpp","Tests/render_panel_preview.py"}
    with zipfile.ZipFile(sys.argv[1]) as prior:
        for n in prior.namelist():
            p=root/n
            assert p.is_file(),n
            if n not in allow:assert p.read_bytes()==prior.read(n),n
        new=(root/"Source/Plugin.cpp").read_text()
        old=prior.read("Source/Plugin.cpp").decode()
        assert new.split("class Editor final")[0]==old.split("class Editor final")[0],"Processor changed"
        # No MIDI or state methods, including editor transport, changed before
        # construction; only the editor look-and-feel, fonts and painting after it.
        assert new.split(" Editor(Processor& p)")[0]==old.split(" Editor(Processor& p)")[0],"Editor model/transport changed"
        print("v0.40 processor, editor transport prefix, bridge and nonvisual files byte-identical.")
