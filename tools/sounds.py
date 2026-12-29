"""The sounds of the Flapperz instrument (FlapSynth in ../../src/FlapperzEngine.h), written to assets/sound.bin.   python tools/sounds.py"""
import struct, wave
from pathlib import Path
import numpy as np
PROJ = Path(__file__).resolve().parents[1]; OUT = PROJ / "build/sound"; SR = 44100; rng = np.random.default_rng(5)


def voice(w, f0, f1, dur, gain, delay=0.0, pan=0.0):          # the same shapes, sweep, envelope and places as the plugin
    n = int(dur * SR); t = np.arange(n) / n; p = np.cumsum(f0 + (f1 - f0) * t) / SR % 1
    x = {"sine": np.sin(2 * np.pi * p), "tri": 4 * np.abs(p - .5) - 1, "square": np.where(p < .5, .7, -.7), "noise": rng.uniform(-1, 1, n)}[w] * np.where(t < .04, t / .04, (1 - t) ** 2) * gain * .707
    o = np.zeros((int(delay * SR) + n, 2)); o[-n:, 0] = x * (1 - pan * .5); o[-n:, 1] = x * (1 + pan * .5); return o
def mix(*v): o = np.zeros((max(map(len, v)), 2)); [o.__setitem__(slice(0, len(x)), o[:len(x)] + x) for x in v]; return np.tanh(o)


crash = [("noise", 600, 120, .09, .42), ("sine", 220, 58, .16, .45)]
SOUNDS = {"flap": [("tri", 260, 620, .085, .28, 0, -.1), ("noise", 800, 400, .04, .14, 0, .1)], "score": [("square", 987.77, 987.77, .075, .20, 0, -.15), ("square", 1318.51, 1318.51, .18, .22, .07, .15)],
          "level": [("tri", 659.25, 659.25, .08, .20, 0, -.2), ("tri", 783.99, 783.99, .08, .20, .08, .2), ("tri", 1046.5, 1046.5, .18, .24, .16)], "crash": crash + [("tri", 420, 140, .28, .24, .10)],
          "crashbest": crash + [("square", 523.25, 523.25, .09, .20, .18, -.2), ("square", 659.25, 659.25, .09, .20, .27, .2), ("square", 783.99, 783.99, .09, .20, .36, -.2), ("tri", 1046.5, 1046.5, .26, .24, .45)],
          "click": [("tri", 392, 529, .10, .22)], "point": [("tri", 587, 792, .08, .20)]}
S = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
M = (-1, -1, -1, -1, 2, 4, 6, 8)
def adpcm(x):
    v = i = 0; o = bytearray((len(x) + 1) // 2)
    for n, s in enumerate(x.tolist()):
        t = S[i]; d = s - v; q = 8 if d < 0 else 0; d = abs(d); e = t >> 3
        for b, k in ((4, 0), (2, 1), (1, 2)):
            if d >= t >> k: q |= b; d -= t >> k; e += t >> k
        v = max(-32768, min(32767, v - e if q & 8 else v + e)); i = max(0, min(88, i + M[q & 7])); o[n >> 1] |= q << (n & 1) * 4
    return bytes(o)


OUT.mkdir(parents=True, exist_ok=True); (PROJ / "assets").mkdir(exist_ok=True); out = [b"FZP1"]
for n, v in SOUNDS.items():
    x = np.round(mix(*(voice(*a) for a in v)) * 32000).astype(np.int16); d = adpcm(x[:, 0]) + adpcm(x[:, 1]); out.append(b"S" + n.encode().ljust(15, b"\0") + struct.pack("<4iI", 2, len(x), 0, 0, len(d)) + d)
    with wave.open(str(OUT / (n + ".wav")), "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes(x.tobytes())
(PROJ / "assets/sound.bin").write_bytes(b"".join(out)); print("sound.bin %d KB" % (sum(map(len, out)) // 1024))
