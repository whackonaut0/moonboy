#!/usr/bin/env python3
"""Does this recording's period match the note that was asked for, or an octave away?

Only the octaves of the wanted note are scored, never an open search: an open search follows whichever
partial is loudest, which is how a marimba can be declared a perfect fifth out when it is simply bright."""
import wave, struct, math, sys

path, note, name = sys.argv[1], int(sys.argv[2]), sys.argv[3]
w = wave.open(path); d = w.readframes(w.getnframes()); sr = w.getframerate()
s = list(struct.unpack('<%dh' % (len(d) // 2), d))[int(sr * 0.04):int(sr * 0.40)]
if not s or max(abs(v) for v in s) < 200:
    print("  FAIL %-14s silent" % name); sys.exit(1)
x = [float(v) for v in s[:8192]]
m = sum(x) / len(x); x = [v - m for v in x]
e0 = sum(v * v for v in x) or 1.0

def score(mid):
    f = 440.0 * 2 ** ((mid - 69) / 12.0)
    lag = int(round(sr / f))
    if lag < 2 or lag >= len(x) - 2: return -1.0
    return max(sum(x[i] * x[i + L] for i in range(0, len(x) - L, 8)) / e0
               for L in (lag - 1, lag, lag + 1) if 2 <= L < len(x))

res = {k: score(note + 12 * k) for k in (-1, 0, 1)}
best = max(res, key=lambda k: res[k])
if best != 0 and res[best] > res[0] * 1.15 + 0.01:
    print("  FAIL %-14s strongest %+d octave out (%s)" % (name, best,
          " ".join("%+d:%.2f" % (k, res[k]) for k in sorted(res))))
    sys.exit(1)
print("  ok   %-14s at the right octave" % name)
