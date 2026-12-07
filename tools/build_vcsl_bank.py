#!/usr/bin/env python3
"""Build a Moonboy sound bank out of the Versilian Community Sample Library (CC0).

VCSL is 5 GB of 44.1 kHz stereo recordings; the console has 1536 KB of 8-bit mono at 22050 Hz, which is
about 71 seconds for every instrument it will ever have. So this picks a few keys per instrument, mixes to
mono, trims the silence off both ends, caps the length, and writes a folder that
tools/make_soundbank.py can build. That second tool does the resampling, the 8-bit conversion, the
normalising and the budget check - this one only chooses and trims.

    python3 tools/build_vcsl_bank.py /tmp/vcsl data/soundbank_vcsl
"""
import os, re, sys, wave, struct, array, pathlib, math

NOTE = {'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
NOTE_RE = re.compile(r'(?<![A-Za-z])([A-G])(#|b)?(-?\d)(?![0-9])')

def midi_of(name):
    """The pitch in a VCSL file name, as MIDI (C4 = 60), or None for an unpitched hit."""
    best = None
    for m in NOTE_RE.finditer(name):
        v = NOTE[m.group(1)] + (1 if m.group(2) == '#' else -1 if m.group(2) == 'b' else 0)
        best = v + (int(m.group(3)) + 1) * 12
    return best

def octave_shift(a, rate, midi):
    """How many octaves the file name is out, by testing the octaves directly.

    VCSL labels octaves inconsistently between instruments - some files call middle C "C3" and some
    "C4". An open pitch search fixes most of it but gets bells and harps wrong, because their strongest
    partial is often not the fundamental. The name is reliable about the pitch CLASS, so this only has to
    decide the octave: it scores the handful of candidate periods and takes the best, which cannot drift
    to an unrelated note."""
    if not a or midi is None: return 0
    n = min(len(a), 16384)
    st = max(0, min(len(a) - n, int(rate * 0.03)))
    x = [float(v) for v in a[st:st + n]]
    if max(abs(v) for v in x) < 200: return 0
    m = sum(x) / len(x)
    x = [v - m for v in x]
    e0 = sum(v * v for v in x) or 1.0

    def score(mid):
        f = 440.0 * 2 ** ((mid - 69) / 12.0)
        lag = int(round(rate / f))
        if lag < 2 or lag >= len(x) - 2: return -1.0
        best = -1.0
        for L in (lag - 1, lag, lag + 1):          # a little slack for tuning
            if L < 2 or L >= len(x): continue
            c = sum(x[i] * x[i + L] for i in range(0, len(x) - L, 8)) / e0
            if c > best: best = c
        return best

    cands = [(score(midi + 12 * k), k) for k in (-2, -1, 0, 1, 2)]
    cands = [c for c in cands if c[0] > -1]
    if not cands: return 0
    best_s, best_k = max(cands)
    # The candidates are only octaves of the name's own pitch class, so taking the strongest cannot land
    # on an unrelated note - the worst case is the octave it already had. A floor keeps a sample that is
    # mostly noise (a cymbal, a clap) from being moved on nothing.
    return best_k if best_s > 0.08 else 0

def read_mono(path):
    w = wave.open(path, 'rb')
    ch, sw, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    raw = w.readframes(n); w.close()
    if sw == 2:
        a = array.array('h'); a.frombytes(raw)
    elif sw == 3:
        a = array.array('h', [int.from_bytes(raw[i:i+3], 'little', signed=True) >> 8
                              for i in range(0, len(raw), 3)])
    elif sw == 1:
        a = array.array('h', [(b - 128) * 256 for b in raw])
    else:
        return None, 0
    if ch > 1:
        a = array.array('h', [int(sum(a[i:i+ch]) / ch) for i in range(0, len(a) - ch + 1, ch)])
    return a, rate

def trim(a, rate, max_sec, head_db=-45, tail_db=-55):
    if not a: return a
    peak = max(1, max(abs(v) for v in a))
    hth, tth = peak * (10 ** (head_db / 20)), peak * (10 ** (tail_db / 20))
    s = 0
    while s < len(a) and abs(a[s]) < hth: s += 1
    e = len(a)
    while e > s and abs(a[e - 1]) < tth: e -= 1
    s = max(0, s - int(rate * 0.004))                     # keep a little of the attack
    cap = int(rate * max_sec)
    if e - s > cap:
        e = s + cap
        # fade the cut end so it does not click
        f = min(int(rate * 0.02), (e - s) // 4)
        for i in range(f):
            a[e - f + i] = int(a[e - f + i] * (1 - i / f))
    return a[s:e]

def write_wav(path, a, rate):
    w = wave.open(path, 'wb')
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
    w.writeframes(a.tobytes()); w.close()

# name, VCSL folder, zones wanted, seconds cap, storage rate, envelope, flags
# "zones" is how many keys to spread across the instrument's range; 0 means one unpitched hit.
B = [
 # ---- keys ----
 ("Grand Piano",   "Chordophones/Zithers/Grand Piano, Steinway B",            3, 1.1, 22050, "attack=0 decay=1400 sustain=0 release=180", ""),
 ("Upright Piano", "Chordophones/Zithers/Upright Piano, Yamaha",              2, 1.0, 22050, "attack=0 decay=1300 sustain=0 release=160", ""),
 ("Harpsichord",   "Chordophones/Zithers/Harpsichord, French",                2, 0.9, 22050, "attack=0 decay=900 sustain=0 release=120",  ""),
 ("FM Piano",      "Electrophones/TX81Z/FM Piano",                            2, 0.9, 22050, "attack=0 decay=1000 sustain=0 release=140", ""),
 ("Clavisynth",    "Electrophones/TX81Z/Clavisynth",                          2, 0.8, 22050, "attack=0 decay=700 sustain=20 release=120",  ""),
 ("Pipe Organ",    "Aerophones/Edge-blown Aerophones/Pipe Organ",             2, 0.7, 22050, "attack=30 decay=0 sustain=100 release=90",  "loop"),
 # ---- plucked and strung ----
 ("Concert Harp",  "Chordophones/Composite Chordophones/Concert Harp",        2, 1.0, 22050, "attack=0 decay=1200 sustain=0 release=160", ""),
 ("Folk Harp",     "Chordophones/Composite Chordophones/Folk Harp",           2, 0.9, 22050, "attack=0 decay=1000 sustain=0 release=140", ""),
 ("Strumstick",    "Chordophones/Composite Chordophones/Strumstick",          2, 0.8, 22050, "attack=0 decay=900 sustain=0 release=120",  ""),
 ("Dan Tranh",     "Chordophones/Zithers/Dan Tranh",                          2, 0.8, 22050, "attack=0 decay=900 sustain=0 release=120",  ""),
 ("Psaltery",      "Chordophones/Zithers/Psaltery, Bowed and Plucked",        2, 0.8, 22050, "attack=0 decay=900 sustain=0 release=130",  ""),
 ("Kalimba",       "Idiophones/Plucked Idiophones/Kalimba, Kenya",            2, 0.7, 22050, "attack=0 decay=800 sustain=0 release=110",  ""),
 # ---- winds ----
 ("Tenor Sax",     "Aerophones/Reed Aerophones/Tenor Saxophone",              2, 0.7, 22050, "attack=40 decay=0 sustain=100 release=110", "loop"),
 ("Saxello",       "Aerophones/Reed Aerophones/Saxello",                      2, 0.7, 22050, "attack=40 decay=0 sustain=100 release=110", "loop"),
 ("Alto Recorder", "Aerophones/Edge-blown Aerophones/Baroque Alto Recorder",  2, 0.6, 22050, "attack=25 decay=0 sustain=100 release=90",  "loop"),
 ("Bass Recorder", "Aerophones/Edge-blown Aerophones/Baroque Bass Recorder",  2, 0.6, 22050, "attack=25 decay=0 sustain=100 release=90",  "loop"),
 ("Ocarina",       "Aerophones/Edge-blown Aerophones/Ocarina, Typical",       2, 0.6, 22050, "attack=25 decay=0 sustain=100 release=90",  "loop"),
 ("Harmonica",     "Aerophones/Free Aerophones/Harmonica-Hohner-Special20-C", 2, 0.6, 22050, "attack=30 decay=0 sustain=100 release=100", "loop"),
 ("Didgeridoo",    "Aerophones/Lip Aerophones/Didgeridoo",                    1, 0.9, 16000, "attack=40 decay=0 sustain=100 release=140", "loop"),
 # ---- tuned percussion ----
 ("Marimba",       "Idiophones/Struck Idiophones/Marimba",                    3, 0.8, 22050, "attack=0 decay=900 sustain=0 release=110",  ""),
 ("Vibraphone",    "Idiophones/Struck Idiophones/Vibraphone",                 2, 1.1, 22050, "attack=0 decay=1500 sustain=0 release=200", ""),
 ("Xylophone",     "Idiophones/Struck Idiophones/Xylophone",                  2, 0.5, 22050, "attack=0 decay=500 sustain=0 release=80",   ""),
 ("Glockenspiel",  "Idiophones/Struck Idiophones/Glockenspiel",               2, 0.9, 22050, "attack=0 decay=1200 sustain=0 release=170", ""),
 ("Balafon",       "Idiophones/Struck Idiophones/Balafon",                    2, 0.7, 22050, "attack=0 decay=800 sustain=0 release=110",  ""),
 ("Tubular Bells", "Idiophones/Struck Idiophones/Tubular Bells 1",            2, 1.3, 22050, "attack=0 decay=1800 sustain=0 release=240", ""),
 ("Hand Chimes",   "Idiophones/Struck Idiophones/Hand Chimes",                2, 1.0, 22050, "attack=0 decay=1300 sustain=0 release=190", ""),
 # ---- the drum kit, one key each ----
 ("Bass Drum",     "Membranophones/Struck Membranophones/Bass Drum 1",        0, 0.45, 22050, "release=40", "oneshot"),
 ("Snare Drum",    "Membranophones/Struck Membranophones/Snare Drum, Modern 1",0, 0.40, 22050, "release=40", "oneshot"),
 ("Tom High",      "Membranophones/Struck Membranophones/Tom 1",              0, 0.45, 22050, "release=40", "oneshot"),
 ("Tom Low",       "Membranophones/Struck Membranophones/Tom 2",              0, 0.50, 22050, "release=40", "oneshot"),
 ("Bongos",        "Membranophones/Struck Membranophones/Bongos",             0, 0.30, 22050, "release=40", "oneshot"),
 ("Conga",         "Membranophones/Struck Membranophones/Conga",              0, 0.40, 22050, "release=40", "oneshot"),
 ("Darbuka",       "Membranophones/Struck Membranophones/Darbuka",            0, 0.30, 22050, "release=40", "oneshot"),
 ("Timpani",       "Membranophones/Struck Membranophones/Timpani 1",          1, 0.90, 22050, "attack=0 decay=1100 sustain=0 release=150", ""),
 ("Hi-Hat",        "Idiophones/Struck Idiophones/Hi-Hat Cymbal",              0, 0.25, 22050, "release=30", "oneshot"),
 ("Crash Cymbal",  "Idiophones/Struck Idiophones/Suspended Cymbal 1",         0, 0.90, 16000, "release=60", "oneshot"),
 # ---- hand percussion and metal ----
 ("Claps",         "Idiophones/Struck Idiophones/Claps",                      0, 0.25, 22050, "release=30", "oneshot"),
 ("Cowbell",       "Idiophones/Struck Idiophones/Cowbells",                   0, 0.35, 22050, "release=40", "oneshot"),
 ("Woodblock",     "Idiophones/Struck Idiophones/Woodblock",                  0, 0.20, 22050, "release=30", "oneshot"),
 ("Claves",        "Idiophones/Struck Idiophones/Claves",                     0, 0.20, 22050, "release=30", "oneshot"),
 ("Tambourine",    "Idiophones/Struck Idiophones/Tambourine 1",               0, 0.35, 22050, "release=40", "oneshot"),
 ("Shaker",        "Idiophones/Struck Idiophones/Shaker, Large",              0, 0.30, 22050, "release=30", "oneshot"),
 ("Triangle",      "Idiophones/Struck Idiophones/Triangles",                  0, 0.80, 16000, "release=60", "oneshot"),
 ("Anvil",         "Idiophones/Struck Idiophones/Anvil",                      0, 0.55, 22050, "release=50", "oneshot"),
 ("Gong",          "Idiophones/Struck Idiophones/Gong 1",                     0, 1.20, 16000, "release=90", "oneshot"),
 ("Brake Drum",    "Idiophones/Struck Idiophones/Brake Drum",                 0, 0.45, 22050, "release=40", "oneshot"),
 ("Slit Drum",     "Idiophones/Struck Idiophones/Slit Drum",                  1, 0.50, 22050, "attack=0 decay=600 sustain=0 release=80", ""),
 ("Vibraslap",     "Idiophones/Struck Idiophones/Vibraslap",                  0, 0.70, 16000, "release=60", "oneshot"),
]

def pick_files(folder, want):
    """Choose `want` keys spread across the instrument's range, or one hit if unpitched."""
    files = []
    for root, _, names in os.walk(folder):
        for n in names:
            if n.lower().endswith('.wav'): files.append(os.path.join(root, n))
    if not files: return []
    scored = []
    for f in files:
        b = os.path.basename(f)
        # prefer a medium velocity and the first round robin, so the bank is consistent
        pen = 0
        low = b.lower()
        for bad, p in (('_v1', 3), ('_v5', 3), ('loud', 2), ('soft', 2), ('rr2', 1), ('rr3', 2),
                       ('var2', 1), ('var3', 2), ('var4', 3), ('legacy', 5)):
            if bad in low: pen += p
        for good, p in (('med', -2), ('_v3', -2), ('rr1', -1), ('var1', -1), ('mf', -2)):
            if good in low: pen += p
        scored.append((midi_of(b), pen, f))
    if want == 0:
        scored.sort(key=lambda t: (t[1], t[2]))
        return [(None, scored[0][2])]
    pitched = [s for s in scored if s[0] is not None]
    if not pitched:
        scored.sort(key=lambda t: (t[1], t[2]))
        return [(None, scored[0][2])]
    best = {}
    for m, pen, f in pitched:
        if m not in best or pen < best[m][0]: best[m] = (pen, f)
    keys = sorted(best)
    if want >= len(keys): chosen = keys
    else:
        step = (len(keys) - 1) / (want - 1) if want > 1 else 0
        chosen = sorted({keys[round(i * step)] for i in range(want)})
    return [(k, best[k][1]) for k in chosen]

def main():
    src, out = sys.argv[1], sys.argv[2]
    sdir = pathlib.Path(out) / "samples"
    sdir.mkdir(parents=True, exist_ok=True)
    lines = ['bank "Moonboy VCSL"',
             'license "CC0 1.0 (public domain dedication)"',
             'credit "Versilian Community Sample Library (VCSL), Versilian Studios, CC0 - https://github.com/sgossner/VCSL"',
             'maxrate 22050', '']
    total = 0
    shifted = []
    for i, (name, folder, want, cap, rate, env, flags) in enumerate(B):
        picks = pick_files(os.path.join(src, folder), want)
        if not picks:
            print("  MISSING  %-16s %s" % (name, folder)); continue
        lines.append('instrument %d "%s" %s%s' % (i, name, env, (' ' + flags.replace('loop', '')).rstrip()
                                                  if flags != 'loop' else ''))
        zones = []
        for zi, (midi, path) in enumerate(picks):
            a, srate = read_mono(path)
            if a is None: continue
            a = trim(a, srate, cap)
            if len(a) < 64: continue
            if midi is not None:
                k = octave_shift(a, srate, midi)
                if k:
                    midi += 12 * k
                    shifted.append((name, k))
            fn = "%02d_%s_%d.wav" % (i, re.sub(r'[^a-z0-9]+', '', name.lower())[:10], zi)
            write_wav(str(sdir / fn), a, srate)
            total += int(len(a) * rate / srate)
            zones.append((midi, fn, rate))
        if not zones:
            lines.pop(); print("  EMPTY    %-16s" % name); continue
        if want == 0 or zones[0][0] is None:
            lines.append('    zone C-1-G9 samples/%s rate=%d root=C4' % (zones[0][1], zones[0][2]))
        else:
            for zi, (midi, fn, r) in enumerate(zones):
                lo = 0 if zi == 0 else (zones[zi - 1][0] + midi) // 2 + 1
                hi = 127 if zi == len(zones) - 1 else (midi + zones[zi + 1][0]) // 2
                lines.append('    zone %d-%d samples/%s rate=%d root=%d' % (lo, hi, fn, r, midi))
        lines.append('')
    pathlib.Path(out, "bank.txt").write_text("\n".join(lines))
    for nm, k in shifted:
        print("  octave fixed  %-16s file name was %+d octave(s) out; used the measured pitch" % (nm, -k))
    print("wrote %s  (%d instruments, about %d KB of samples before the builder packs them)"
          % (out, len(B), total // 1024))

main()
