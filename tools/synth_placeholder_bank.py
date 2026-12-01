#!/usr/bin/env python3
"""Synthesise the PLACEHOLDER Moonboy instrument bank into data/soundbank/ (WAV files + bank.txt).

Every sound is computed from mathematical formulas in this file (sine sums, filtered noise from a fixed-seed random generator,
Karplus-Strong plucks). No recording, sample, SoundFont or other third-party material is used anywhere.
The project owner replaces this bank with their own soundfont later (tools/make_soundbank.py import-sf2).

Run:  python3 tools/synth_placeholder_bank.py        then:  python3 tools/make_soundbank.py build
Standard library only. Output is deterministic.
"""
import math, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_soundbank import write_wav, note_name          # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'data', 'soundbank')
TAU = 2 * math.pi

class Rng:
    """Fixed linear congruential generator, so the output never depends on the Python version."""
    def __init__(self, seed): self.x = seed & 0xFFFFFFFF
    def r(self):
        self.x = (self.x * 1664525 + 1013904223) & 0xFFFFFFFF
        return (self.x >> 8) / 8388608.0 - 1.0

def freq_of(midi): return 440.0 * 2.0 ** ((midi - 69) / 12.0)

def normalise(x, peak=0.9):
    m = max(abs(v) for v in x) or 1.0
    return [v * peak / m for v in x]

def soft_clip(v, knee=0.9):
    a = abs(v)
    if a <= knee: return v
    return math.copysign(knee + (1.0 - knee) * math.tanh((a - knee) / (1.0 - knee)), v)

def hp(x): return [x[i] - (x[i - 1] if i else 0.0) for i in range(len(x))]

def lp(x, a):
    y = 0.0; out = []
    for v in x:
        y += a * (v - y); out.append(y)
    return out

def fade_end(x, frac=0.06):
    n = max(2, int(len(x) * frac))
    for i in range(n): x[len(x) - 1 - i] *= i / n
    return x

# --------------------------------------------------------------------------------------------------- looped tones
def tone(midi, rate, harm, head_ms=60, bright=0.0, noise=0.0, seed=1, min_loop=96):
    """A sustained tone: a head (the spectrum settles from 'bright' to steady over head_ms) followed by a loop of whole periods."""
    f = freq_of(midi)
    n = max(4, int(round(rate / f)))                     # frames per period
    fn = rate / n
    tune = 1200.0 * math.log2(f / fn)                    # cents the stored rate must be raised/lowered so the root key is exactly in tune
    head = int(round(head_ms * rate / 1000.0 / n)) * n
    loop = max(1, int(math.ceil(min_loop / n))) * n
    kmax = max(1, int(0.4 * rate / fn))
    amps = [(k, harm(k)) for k in range(1, kmax + 1)]
    amps = [(k, a) for k, a in amps if a]
    sin_t = [math.sin(TAU * j / n) for j in range(n)]
    rng = Rng(seed); out = []
    base2 = sum(a * a for _, a in amps)
    for i in range(head + loop):
        w = max(0.0, 1.0 - i / head) ** 2 if head else 0.0
        x = 0.0; eff2 = 0.0
        for k, a in amps:
            ak = a * ((1.0 + bright * w) ** ((k - 1) / 4.0))
            eff2 += ak * ak
            x += ak * sin_t[(k * i) % n]
        x *= math.sqrt(base2 / eff2)                     # a brighter head is not a louder head: the loudness (RMS) stays the same
        if noise and w: x += noise * w * rng.r()
        out.append(x)
    steady = max(abs(v) for v in out[head:]) or 1.0       # level the loop to full scale; a spiky head is squashed gently instead of making the loop quiet
    out = [soft_clip(v * 0.9 / steady) for v in out]
    return out, tune, (head, head + loop)

def harm_saw(lp_k=0):
    return lambda k: (1.0 / k) / (1.0 + (k / lp_k) ** 2 if lp_k else 1.0)
def harm_list(d):
    return lambda k: d.get(k, 0.0)
def harm_formant(f0, formants):
    return lambda k: 0.02 / k + sum(g * math.exp(-((k * f0 - fc) / bw) ** 2) for fc, bw, g in formants)

# ----------------------------------------------------------------------------------------------------- plucked strings
def pluck(midi, rate, dur, decay, soften, seed):
    f = freq_of(midi)
    n = max(2, int(rate / f - 0.5))
    fn = rate / (n + 0.5)
    tune = 1200.0 * math.log2(f / fn)
    rng = Rng(seed)
    buf = [rng.r() for _ in range(n)]
    for _ in range(soften): buf = lp(buf, 0.6)
    out = []; idx = 0
    for _ in range(int(dur * rate)):
        v = buf[idx]; out.append(v)
        buf[idx] = decay * 0.5 * (v + buf[(idx + 1) % n])
        idx = (idx + 1) % n
    return fade_end(normalise(out)), tune

def bell(midi, rate, dur):
    f = freq_of(midi); out = [0.0] * int(dur * rate)
    for ratio, amp, tau in ((1.0, 1.0, 0.55), (2.756, 0.6, 0.35), (5.404, 0.4, 0.22), (8.933, 0.25, 0.12), (13.34, 0.12, 0.06)):
        fr = f * ratio
        if fr > rate * 0.45: continue
        for i in range(len(out)): out[i] += amp * math.exp(-i / rate / tau) * math.sin(TAU * fr * i / rate)
    return fade_end(normalise(out))

def marimba(midi, rate, dur):
    f = freq_of(midi); out = []
    for i in range(int(dur * rate)):
        t = i / rate
        out.append(math.exp(-t / 0.16) * math.sin(TAU * f * t) + 0.45 * math.exp(-t / 0.03) * math.sin(TAU * f * 3.97 * t))
    return fade_end(normalise(out))

# ------------------------------------------------------------------------------------------------------------- drums
def sweep(rate, dur, f0, f1, tf, tau, click=0.0, seed=3):
    rng = Rng(seed); out = []; ph = 0.0
    for i in range(int(dur * rate)):
        t = i / rate
        ph += TAU * (f1 + (f0 - f1) * math.exp(-t / tf)) / rate
        out.append(math.exp(-t / tau) * math.sin(ph) + click * rng.r() * math.exp(-t / 0.002))
    return fade_end(normalise(out))

def noise_burst(rate, dur, tau, seed, hp_n=1, lp_a=1.0, tone_f=0.0, tone_amp=0.0, tone_tau=0.05):
    rng = Rng(seed)
    x = [rng.r() for _ in range(int(dur * rate))]
    for _ in range(hp_n): x = hp(x)
    if lp_a < 1.0: x = lp(x, lp_a)
    out = []
    for i, v in enumerate(x):
        t = i / rate
        s = v * math.exp(-t / tau)
        if tone_amp: s += tone_amp * math.exp(-t / tone_tau) * math.sin(TAU * tone_f * t)
        out.append(s)
    return fade_end(normalise(out))

def clap(rate, seed=7):
    rng = Rng(seed); n = int(0.22 * rate)
    x = lp(hp([rng.r() for _ in range(n)]), 0.55)
    out = []
    for i, v in enumerate(x):
        t = i / rate
        e = sum(math.exp(-(t - b) / 0.004) for b in (0.0, 0.009, 0.018) if t >= b) + 0.7 * math.exp(-t / 0.05)
        out.append(v * e)
    return fade_end(normalise(out))

def metal(rate, dur, partials, tau, noise_amp=0.0, seed=9):
    rng = Rng(seed); out = []
    for i in range(int(dur * rate)):
        t = i / rate
        s = sum(a * math.sin(TAU * f * t) for f, a in partials if f < rate * 0.45)
        out.append(math.exp(-t / tau) * (s + noise_amp * rng.r()))
    return fade_end(normalise(out))

# ------------------------------------------------------------------------------------------------------------- bank
INSTRUMENTS = []                    # (number, name, attack, decay, sustain, release, oneshot, [(lo, hi, filename, root-or-None)])
FILES = {}                          # filename -> (rate, data, root, tune, loop)

def add_file(fn, rate, data, root=None, tune=0.0, loop=None):
    FILES[fn] = (rate, data, root, tune, loop)

def melodic(num, name, adsr, key, rate, build, zones=((0, 59, 48), (60, 127, 72))):
    zs = []
    for lo, hi, root in zones:
        data, tune, loop = build(root, rate)
        fn = '%s_%s.wav' % (key, note_name(root).lower().replace('#', 's'))
        add_file(fn, rate, data, root, tune, loop)
        zs.append((lo, hi, fn, None))
    INSTRUMENTS.append((num,) + (name,) + adsr + (False, zs))

def melodic_tone(num, name, adsr, key, rate, harm, head_ms, bright=0.0, noise=0.0, zones=((0, 59, 48), (60, 127, 72))):
    melodic(num, name, adsr, key, rate, lambda root, r: tone(root, r, harm, head_ms, bright, noise, seed=num * 17 + root), zones)

def melodic_pluck(num, name, adsr, key, rate, dur, decay, soften, zones):
    def build(root, r):
        d, t = pluck(root, r, dur, decay, soften, seed=num * 31 + root)
        return d, t, None
    melodic(num, name, adsr, key, rate, build, zones)

def build_all():
    bass_zones = ((0, 47, 36), (48, 127, 60))
    # (attack ms, decay ms, sustain %, release ms)
    melodic_tone(0, 'Soft Piano', (0, 1500, 0, 160), 'piano', 16000, harm_list({k: 1.0 / k ** 1.15 for k in range(1, 40)}), 220, bright=2.2)
    melodic_tone(1, 'Electric Piano', (0, 1100, 8, 140), 'epiano', 16000, harm_list({1: 1.0, 2: 0.55, 3: 0.12, 7: 0.22, 8: 0.1}), 140, bright=3.0)
    def bell_build(root, r): return bell(root, r, 0.9), 0.0, None
    melodic(2, 'Glass Bell', (0, 0, 100, 350), 'bell', 22050, bell_build, zones=((0, 127, 72),))
    def mar_build(root, r): return marimba(root, r, 0.45), 0.0, None
    melodic(3, 'Marimba', (0, 0, 100, 120), 'marimba', 11025, mar_build)
    melodic_tone(4, 'Vibraphone', (0, 1800, 0, 260), 'vibes', 16000, harm_list({1: 1.0, 4: 0.12, 10: 0.04}), 70, bright=1.5)
    melodic_pluck(5, 'Harp', (0, 0, 100, 140), 'harp', 16000, 0.9, 0.9985, 2, ((0, 59, 48), (60, 127, 72)))
    melodic_pluck(6, 'Nylon Guitar', (0, 0, 100, 110), 'guitar', 16000, 0.7, 0.996, 4, ((0, 59, 48), (60, 127, 72)))
    melodic_tone(7, 'Pipe Organ', (8, 0, 100, 40), 'organ', 16000, harm_list({1: 1.0, 2: 0.7, 3: 0.45, 4: 0.35, 6: 0.22, 8: 0.15}), 40, bright=0.3)
    melodic_tone(8, 'Strings', (230, 0, 100, 260), 'strings', 16000, harm_saw(6), 80, bright=0.6)
    f0 = lambda midi: freq_of(midi)
    def choir(root, r):
        return tone(root, r, harm_formant(f0(root), ((700, 260, 1.0), (1150, 320, 0.6), (2600, 500, 0.12))), 120, 0.4, 0.05, seed=900 + root)
    melodic(9, 'Choir Ooh', (170, 0, 100, 260), 'choir', 16000, choir)
    melodic_tone(10, 'Brass', (45, 90, 80, 90), 'brass', 16000, harm_saw(7), 60, bright=2.6)
    melodic_tone(11, 'Flute', (70, 0, 100, 120), 'flute', 16000, harm_list({1: 1.0, 2: 0.16, 3: 0.05}), 90, bright=0.5, noise=0.25)
    melodic_tone(12, 'Clarinet', (35, 0, 100, 80), 'clarinet', 16000, harm_list({1: 1.0, 3: 0.62, 5: 0.34, 7: 0.2, 9: 0.1, 11: 0.05}), 50, bright=0.8)
    melodic_tone(13, 'Whistle', (90, 0, 100, 140), 'whistle', 16000, harm_list({1: 1.0, 2: 0.03}), 50, noise=0.05, zones=((0, 71, 60), (72, 127, 84)))
    melodic_tone(14, 'Reed Lead', (20, 0, 100, 70), 'reedlead', 16000, harm_list({1: 0.6, 2: 1.0, 3: 0.9, 4: 0.55, 5: 0.4, 6: 0.25, 7: 0.15, 8: 0.08}), 60, bright=0.8, noise=0.05, zones=((0, 59, 48), (60, 127, 72)))
    melodic_tone(15, 'Saw Lead', (6, 0, 100, 60), 'sawlead', 16000, harm_saw(9), 50, bright=1.2)
    melodic_tone(16, 'Warm Pad', (420, 0, 100, 600), 'pad', 16000, harm_list({1: 1.0, 2: 0.55, 3: 0.3, 4: 0.18, 5: 0.1, 6: 0.06}), 150, bright=0.4)
    melodic_tone(17, 'Sub Bass', (0, 0, 100, 60), 'subbass', 11025, harm_list({1: 1.0, 2: 0.18}), 20, zones=bass_zones)
    melodic_tone(18, 'Synth Bass', (0, 320, 55, 70), 'synbass', 16000, harm_saw(3.5), 70, bright=2.0, zones=bass_zones)
    melodic_pluck(19, 'Pluck Bass', (0, 0, 100, 70), 'pluckbass', 11025, 0.8, 0.9965, 3, bass_zones)
    melodic_tone(20, 'Round Bass', (0, 0, 100, 50), 'roundbass', 11025, harm_list({1: 1.0, 2: 0.5, 3: 0.28, 4: 0.14, 5: 0.06}), 30, bright=1.0, zones=bass_zones)
    # 21: drum kit, one key per drum (General MIDI positions), every sample plays to its end
    drums = [
        (35, 'kick', 22050, sweep(22050, 0.28, 150, 46, 0.035, 0.09, click=0.3, seed=11)),
        (36, 'kick', None, None),
        (37, 'rim', 22050, noise_burst(22050, 0.05, 0.006, 21, hp_n=1, tone_f=1700, tone_amp=1.4, tone_tau=0.006)),
        (38, 'snare', 22050, noise_burst(22050, 0.24, 0.07, 22, hp_n=1, tone_f=190, tone_amp=0.9, tone_tau=0.05)),
        (39, 'clap', 22050, clap(22050)),
        (41, 'tomlow', 22050, sweep(22050, 0.32, 125, 82, 0.05, 0.12, click=0.15, seed=12)),
        (42, 'hatclosed', 22050, noise_burst(22050, 0.07, 0.014, 23, hp_n=2)),
        (45, 'tommid', 22050, sweep(22050, 0.28, 175, 118, 0.05, 0.11, click=0.15, seed=13)),
        (46, 'hatopen', 16000, noise_burst(16000, 0.32, 0.11, 24, hp_n=2)),
        (48, 'tomhigh', 22050, sweep(22050, 0.26, 240, 165, 0.05, 0.10, click=0.15, seed=14)),
        (49, 'crash', 16000, noise_burst(16000, 0.95, 0.30, 25, hp_n=2, tone_f=2900, tone_amp=0.25, tone_tau=0.2)),
        (51, 'ride', 16000, metal(16000, 0.65, ((3130, 1.0), (4120, 0.8), (5410, 0.6), (6040, 0.5), (2210, 0.4)), 0.22, noise_amp=0.25)),
        (56, 'cowbell', 22050, metal(22050, 0.3, ((540, 1.0), (810, 0.9), (1620, 0.25)), 0.09)),
    ]
    zs = []; kick_fn = None
    for key, nm, rate, data in drums:
        if nm == 'kick' and data is None: zs.append((key, key, kick_fn, key)); continue
        fn = 'drum_%s.wav' % nm
        add_file(fn, rate, data, key, 0.0, None)
        if nm == 'kick': kick_fn = fn
        zs.append((key, key, fn, key))
    INSTRUMENTS.append((21, 'Drum Kit', 0, 0, 100, 40, True, sorted(zs)))
    # 22: wind, a looping filtered-noise bed
    rng = Rng(77); n = 6000; xf = 800
    raw = lp(lp([rng.r() for _ in range(n + xf)], 0.18), 0.35)
    seam = []
    for i in range(n):
        if i < xf:
            a = math.sin(0.5 * math.pi * i / xf); b = math.cos(0.5 * math.pi * i / xf)
            seam.append(raw[i] * a + raw[n + i] * b)
        else: seam.append(raw[i])
    add_file('wind.wav', 11025, normalise(seam), 60, 0.0, (0, n))
    INSTRUMENTS.append((22, 'Wind', 250, 0, 100, 500, False, [(0, 127, 'wind.wav', None)]))

def main():
    build_all()
    os.makedirs(os.path.join(OUT, 'samples'), exist_ok=True)
    for fn in os.listdir(os.path.join(OUT, 'samples')):
        if fn.endswith('.wav'): os.remove(os.path.join(OUT, 'samples', fn))
    for fn, (rate, data, root, tune, loop) in sorted(FILES.items()):
        write_wav(os.path.join(OUT, 'samples', fn), rate, data, root, tune, loop)
    L = ['; The PLACEHOLDER Moonboy instrument bank. Generated by tools/synth_placeholder_bank.py: every sound is computed from formulas',
         '; (sine sums, filtered noise, Karplus-Strong plucks). No recording, sample or soundfont from anywhere else is in it.',
         '; The project owner replaces it with their own soundfont:  python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank', '',
         'bank "Moonboy placeholder bank (synthesised)"',
         'license "Unassigned. Generated by script from formulas, no third-party material. The project owner chooses the licence."',
         'maxrate 22050', '']
    for num, name, atk, dec, sus, rel, oneshot, zs in INSTRUMENTS:
        L.append('instrument %d "%s" attack=%d decay=%d sustain=%d release=%d%s' % (num, name, atk, dec, sus, rel, ' oneshot' if oneshot else ''))
        for lo, hi, fn, root in zs:
            keys = note_name(lo) if lo == hi else '%s-%s' % (note_name(lo), note_name(hi))
            L.append('    zone %s samples/%s%s' % (keys, fn, (' root=%d' % root) if root is not None else ''))
        L.append('')
    open(os.path.join(OUT, 'bank.txt'), 'w', newline='\n').write('\n'.join(L))
    total = sum(len(d) for _, d, _, _, _ in FILES.values())
    print('wrote %d WAV files (%d frames) and bank.txt to %s' % (len(FILES), total, OUT))

if __name__ == '__main__':
    main()
