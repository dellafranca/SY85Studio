"""Optional: validate the compiled reference index against a user-owned factory .zip/.syx.
No factory message bytes are written into this project.
"""
import argparse
import json
import pathlib
import re
import zipfile
import collections
p = argparse.ArgumentParser()
p.add_argument("factory_file", type=pathlib.Path)
args = p.parse_args()
if args.factory_file.suffix.lower() == ".zip":
    with zipfile.ZipFile(args.factory_file) as z:
        data = z.read("SY85_SYNTH_ALL.syx")
else:
    data = args.factory_file.read_bytes()
found = {}
for frame in data.split(b"\xf7"):
    if not frame:
        continue
    assert frame[0] == 0xf0
    frame += b"\xf7"
    kind = frame[14:16]
    if kind not in (b"VC", b"PF", b"DR"):
        continue
    assert sum(frame[6:-1]) % 128 == 0
    assert frame[4]*128 + frame[5] == len(frame)-8
    assert frame[30] % 3 == 0
    key = (kind == b"PF", frame[30]//3, frame[31])
    assert key not in found
    wave = frame[152]*128 + frame[153] if kind == b"VC" and (frame[151] & 3) == 0 else 0
    layers = sum(bool(frame[i+2] & 1) for i in (116,159,202,245)) if kind == b"PF" else 0
    found[key] = (kind == b"DR", frame[105:113].decode("ascii").strip(), wave, layers)
source = pathlib.Path(__file__).resolve().parents[1] / "Source/FactoryDirectory.h"
pat = re.compile(r'^\s*\{(true|false),(\d+),(\d+),(true|false),("(?:[^"\\]|\\.)*"),(\d+),(\d+)\},$')
rows = {}
for line in source.read_text().splitlines():
    if (m := pat.match(line)):
        perf, bank, slot, drum, name, wave, layers = m.groups()
        key = (perf=="true",int(bank),int(slot))
        assert key not in rows
        rows[key] = (drum=="true",json.loads(name),int(wave),int(layers))
assert rows == found
assert len(rows) == 384
print("384 unique slots: exact address, name, waveform reference and active-layer count match the supplied factory source.")
