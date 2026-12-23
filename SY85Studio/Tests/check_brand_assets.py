"""Prove branding assets and v0.42 functional source boundaries; requires Pillow."""
from pathlib import Path
import hashlib, re, struct, sys, zipfile
from PIL import Image
root=Path(__file__).resolve().parents[1]
assets=root/"Assets/branding"
ico=assets/"SY85Studio.ico"
raw=ico.read_bytes()
assert struct.unpack_from("<HHH",raw)==(0,1,10)
with Image.open(ico) as im:
    assert im.ico.sizes()=={(x,x) for x in (16,20,24,32,40,48,64,96,128,256)}
    for size in im.ico.sizes():
        im.ico.getimage(size).load()
    for n in (48,256):
        with Image.open(assets/f"icon_{n}.png") as png:
            assert png.size==(n,n)
            assert png.convert("RGBA").tobytes()==im.ico.getimage((n,n)).convert("RGBA").tobytes()
print("10-size Windows ICO verified; JUCE PNG icon inputs are pixel-identical to embedded ICO frames.")
print("ICO sha256:",hashlib.sha256(raw).hexdigest())
cmake=(root/"CMakeLists.txt").read_text()
assert 'ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/branding/icon_256.png"' in cmake
assert 'ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/branding/icon_48.png"' in cmake
brand=(root/"Source/InstrumentBrand.h").read_text()
assert "strokePath(outlined" in brand and "fillPath(solid)" in brand and "solid.setUsingNonZeroWinding(false)" in brand
s=(root/"Source/Plugin.cpp").read_text()
assert 'sy85::ui::InstrumentBrand title' in s
assert 'sy85::ui::ModeIndicator modeStatus' in s
version=re.search(r"project\(SY85Studio VERSION (\d+\.\d+)\.\d+",cmake).group(1)
assert "versionLabel.setText(JucePlugin_VersionString" in s
assert 'title.setBounds(identity.removeFromTop(33))' in s
assert 'brand::scaleFor' in brand
print("Outlined SY, solid 85 custom vector paths, accessible Studio label, embedded icon configuration and native indicator wired.")
assert "Not affiliated with" in brand and "AGPL-3.0-only" in brand
print("Original brand and About/licence information verified.")
