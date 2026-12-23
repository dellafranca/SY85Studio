"""Create deterministic, artificial SY85 VC frames for offline tests only.

No captured patch, ROM, or external file is used. Values are arbitrary test
inputs, not a playable or hardware-validated sound. Do not send to a synth.
"""
import argparse
import hashlib
from pathlib import Path

HERE = Path(__file__).resolve().parent

# Absolute offsets: independently chosen, in-range parameter test values.
FIELDS = {
    33: 2, 34: 25, 35: 1, 66: 71, 67: 82,
    79: 7, 83: 3, 85: 42, 92: 63, 93: 54, 94: 47, 95: 36,
    100: 63, 101: 70, 115: 47, 116: 54, 117: 61,
    122: 82, 123: 89, 124: 96, 129: 117, 130: 124, 131: 3,
    141: 45, 142: 32, 143: 66, 144: 73, 145: 53, 146: 87,
    147: 94, 148: 94, 149: 101,
    # Nonzero opaque-byte sentinel; waveform reference 128 exercises catalog lookup.
    150: 17, 151: 0, 152: 1, 153: 0, 155: 1,
    157: 15, 158: 22, 159: 29, 160: 36,
    161: 49, 162: 56, 163: 63, 164: 70, 165: 77,
    170: 39, 171: 46, 172: 113, 173: 120, 174: 127,
    182: 48, 183: 55, 184: 62, 185: 5, 186: 12,
    187: 19, 188: 26, 189: 115, 205: 42, 206: 53, 208: 67,
    212: 31, 213: 38, 214: 45, 215: 52, 216: 59, 217: 2,
    218: 9, 219: 16, 220: 23, 221: 30, 222: 37, 223: 44,
    224: 51, 226: 89,
}


def frame(cutoff):
    b = bytearray(239)
    b[:6] = bytes([0xF0, 0x43, 0, 0x7A, 1, 103])
    b[6:16] = b"LM  0065VC"
    b[30] = 127
    b[105:113] = b"SP Test1"
    for offset, value in FIELDS.items():
        b[offset] = value
    b[211] = cutoff
    b[-2] = -sum(b[6:-2]) % 128
    b[-1] = 0xF7
    assert all(value < 128 for value in b[1:-1])
    assert b[4] * 128 + b[5] == len(b) - 8
    assert sum(b[6:-1]) % 128 == 0
    return bytes(b)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Verify existing bytes without changing files")
    opts = parser.parse_args()
    first, second = frame(62), frame(8)
    assert [i for i, (a, b) in enumerate(zip(first, second)) if a != b] == [211, 237]
    for name, data in (("test.syx", first), ("test_cutoff2.syx", second)):
        path = HERE / name
        if opts.check:
            if not path.is_file() or path.read_bytes() != data:
                raise SystemExit(f"FAIL: {name} differs from synthetic generator")
        else:
            path.write_bytes(data)
        print(f"{'PASS' if opts.check else 'Generated'} {name}: {len(data)} bytes SHA256 {hashlib.sha256(data).hexdigest()}")


if __name__ == "__main__":
    main()
