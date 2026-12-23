"""Generate the original SY85 Studio startup signature; no external samples."""
import math
import pathlib
import struct
import wave

RATE = 48000
SECONDS = 1.55
TAU = 2 * math.pi
OUT = pathlib.Path(__file__).with_name("startup_motif.wav")

def freq(note):
    return 440.0 * 2 ** ((note - 69) / 12)

def fade(t, length, attack, release):
    if t < 0 or t >= length:
        return 0.0
    a = min(1.0, t / attack, (length - t) / release)
    return math.sin(math.pi * 0.5 * a) ** 2

def osc(hz, t, phase=0):
    return math.sin(TAU * hz * t + phase)

def pan(value, position):
    angle = (position + 1) * math.pi / 4
    return value * math.cos(angle), value * math.sin(angle)

# D6/9 colour: warm soft additive pads, low D bass, four rising mallets.
# All phases, pitches, envelopes and timing are original to this project.
PAD = ((50, -.48), (57, .45), (59, -.23), (64, .32), (66, .08))
MALLET = ((74, .11, -.32), (78, .31, .20), (83, .52, -.15), (88, .76, .37))
def synth(t):
    l = r = 0.0
    for note, p in PAD:
        f = freq(note)
        e = fade(t, 1.55, .13, .52)
        # Two close oscillator components per note; no delay or effects.
        tone = .055 * e * (
            .62 * osc(f, t) + .21 * osc(f * 2, t, .4)
            + .09 * osc(f * 3.001, t, .8) + .08 * osc(f * 1.003, t, .6)
        )
        a, b = pan(tone, p); l += a; r += b
    bass = .135 * fade(t, 1.47, .035, .43) * (
        .78 * osc(freq(38), t) + .18 * osc(freq(38) * 2, t) + .04 * osc(freq(38)*3,t)
    )
    a, b = pan(bass, 0); l += a; r += b
    for note, start, p in MALLET:
        x = t - start
        e = fade(x, .73, .006, .18)
        if e:
            f = freq(note)
            tone = .21 * e * (
                .67 * math.exp(-4.9*x) * osc(f, x)
                + .18 * math.exp(-9*x) * osc(f*2.01, x)
                + .10 * math.exp(-14*x) * osc(f*3.97, x)
                + .05 * math.exp(-24*x) * osc(f*6.83, x)
            )
            a, b = pan(tone, p); l += a; r += b
    end = fade(t, SECONDS, .018, .065)
    return l * end, r * end

def main():
    frames = [synth(n / RATE) for n in range(round(RATE * SECONDS))]
    peak = max(abs(sample) for frame in frames for sample in frame)
    gain = .1599 / peak   # conservative -15.9 dBFS peak
    frames[0] = frames[-1] = (0., 0.)
    with wave.open(str(OUT), "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<hh", *(round(x*gain*32767) for x in pair)) for pair in frames))
    print(f"{OUT.name}: {len(frames)} stereo frames at {RATE} Hz; peak {20*math.log10(.16):.1f} dBFS")

if __name__ == "__main__":
    main()
