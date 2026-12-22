#!/usr/bin/env python3
"""Moonboy instrument bank tool (Python 3, standard library only).

  make_soundbank.py build [DIR]            DIR (default data/soundbank) holds bank.txt and WAV files. Writes
                                           core/mb_soundbank.c and docs/INSTRUMENTS.md.
  make_soundbank.py build --check [DIR]    Same, but only checks that the two files on disk are up to date (exit 1 if not).
  make_soundbank.py build DIR --out OUT    Writes mb_soundbank.c and INSTRUMENTS.md into OUT instead, leaving the console's own bank alone.
  make_soundbank.py import-sf2 FILE.sf2 OUTDIR [--gm] [--map BANK:PRESET=INST ...] [--list]
                                           Converts a SoundFont 2 file into a DIR that "build" understands (WAV files + bank.txt),
                                           so you can look at it and edit it before building.

The bank is part of the console, like the palettes: every game uses the same instruments. See docs/INSTRUMENTS.md.
Every sample is stored as 8-bit and scaled so its loudest point is full scale; samples that are not looped get a very short
fade to silence at their end (at most 64 frames).
bank.txt syntax (';' starts a comment):

  bank "Name"                 license "text"            credit "text"      (credit may repeat)
  maxrate 22050               samples recorded faster than this are converted down to it
  instrument 3 "Soft Piano" attack=0 decay=900 sustain=0 release=120 [oneshot]
      attack, decay and release are milliseconds, sustain is a level in percent; oneshot = the sample always plays to its end.
      Defaults: attack=0 decay=0 sustain=100 release=40.
  zone C1-B3 piano_low.wav [root=C3] [loop=A-B | loop=none] [tune=CENTS] [rate=HZ]
      keys LO-HI play this WAV. root, loop and tune come from the WAV (a 'smpl' chunk, which sample editors write) unless given here.
      rate= stores the sample at a lower rate to save space.
"""
import argparse, array, math, os, re, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AUDIO_RATE = 22050
TICK_SAMPLES = 184
MAX_INST = 128
MAX_SAMPLES = 1023
MAX_ZONES = 1023
MAX_ZONES_PER_INST = 255
MAX_FRAMES = 65535
MAX_BYTES = 1536 * 1024
MAX_ATTACK_MS = int(255 * TICK_SAMPLES * 1000 / AUDIO_RATE)      # 2128
DEFAULT_RELEASE = int(round(40 * AUDIO_RATE / (1000.0 * TICK_SAMPLES)))

class BankError(Exception):
    pass

NOTE_SEMI = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']

def note_name(n):
    return '%s%d' % (NOTE_NAMES[n % 12], n // 12 - 1)

def parse_key(s, what='key'):
    """'C4' -> 60 (C4 = middle C, A4 = 69 = 440 Hz); a plain number 0..127 is a MIDI note number."""
    if re.fullmatch(r'\d+', s):
        v = int(s)
    else:
        m = re.fullmatch(r'([A-Ga-g])([#b]?)(-?\d+)', s)
        if not m:
            raise BankError("%s: '%s' is not a note (write C4, F#3, Bb2 or a MIDI number 0..127)" % (what, s))
        v = 12 * (int(m.group(3)) + 1) + NOTE_SEMI[m.group(1).upper()] + (1 if m.group(2) == '#' else -1 if m.group(2) == 'b' else 0)
    if not 0 <= v <= 127:
        raise BankError("%s: '%s' is outside the MIDI range 0..127" % (what, s))
    return v

# ----------------------------------------------------------------------------------------------------------- WAV I/O
class Wav:
    def __init__(self):
        self.rate = 0; self.data = []; self.root = None; self.tune = 0.0; self.loop = None

def read_wav(path):
    try:
        raw = open(path, 'rb').read()
    except OSError as e:
        raise BankError("cannot read '%s': %s" % (path, e.strerror))
    if raw[:4] != b'RIFF' or raw[8:12] != b'WAVE':
        raise BankError("'%s' is not a WAV file" % path)
    pos = 12; fmt = None; pcm = None; w = Wav()
    while pos + 8 <= len(raw):
        cid = raw[pos:pos + 4]; size = struct.unpack_from('<I', raw, pos + 4)[0]; body = raw[pos + 8:pos + 8 + size]
        if cid == b'fmt ' and len(body) >= 16:
            tag, ch, rate, _, align, bits = struct.unpack_from('<HHIIHH', body, 0)
            if tag == 0xFFFE and len(body) >= 26:
                tag = struct.unpack_from('<H', body, 24)[0]
            fmt = (tag, ch, rate, align, bits)
        elif cid == b'data':
            pcm = body
        elif cid == b'smpl' and len(body) >= 36:
            _, _, _, unity, frac, _, _, nloops, _ = struct.unpack_from('<9I', body, 0)
            if unity <= 127:
                w.root = unity; w.tune = frac / 4294967296.0 * 100.0
                if w.tune > 50: w.root = min(127, unity + 1); w.tune -= 100.0
            if nloops >= 1 and len(body) >= 36 + 24:
                _, _, ls, le, _, _ = struct.unpack_from('<6I', body, 36)
                w.loop = (ls, le + 1)                              # a WAV loop end is the last frame played; ours is one past it
        pos += 8 + size + (size & 1)
    if fmt is None or pcm is None:
        raise BankError("'%s' has no fmt or data chunk" % path)
    tag, ch, rate, align, bits = fmt
    if ch < 1: raise BankError("'%s': zero channels" % path)
    n = len(pcm) // align if align else 0
    if tag == 1 and bits == 8:
        vals = [(b - 128) / 128.0 for b in pcm[:n * align]]
    elif tag == 1 and bits == 16:
        a = array.array('h'); a.frombytes(pcm[:n * align])
        if sys.byteorder == 'big': a.byteswap()
        vals = [x / 32768.0 for x in a]
    elif tag == 1 and bits == 24:
        vals = []
        for i in range(0, n * align, 3):
            x = pcm[i] | (pcm[i + 1] << 8) | (pcm[i + 2] << 16)
            vals.append((x - (1 << 24) if x & 0x800000 else x) / 8388608.0)
    elif tag == 1 and bits == 32:
        a = array.array('i'); a.frombytes(pcm[:n * align])
        if sys.byteorder == 'big': a.byteswap()
        vals = [x / 2147483648.0 for x in a]
    elif tag == 3 and bits == 32:
        a = array.array('f'); a.frombytes(pcm[:n * align])
        if sys.byteorder == 'big': a.byteswap()
        vals = list(a)
    else:
        raise BankError("'%s': unsupported WAV format (tag %d, %d bits). Use 8, 16, 24 or 32 bit PCM or 32 bit float." % (path, tag, bits))
    if ch > 1:
        vals = [sum(vals[i:i + ch]) / ch for i in range(0, len(vals) - ch + 1, ch)]
    if not vals:
        raise BankError("'%s' contains no audio" % path)
    w.rate = rate; w.data = vals
    return w

def write_wav(path, rate, data, root=None, tune_cents=0.0, loop=None):
    """data: floats -1..1. root/tune/loop (exclusive end) go into a standard 'smpl' chunk."""
    pcm = array.array('h', [max(-32768, min(32767, int(round(x * 32767)))) for x in data])
    if sys.byteorder == 'big': pcm.byteswap()
    body = pcm.tobytes()
    fmt = struct.pack('<HHIIHH', 1, 1, rate, rate * 2, 2, 16)
    chunks = b'fmt ' + struct.pack('<I', 16) + fmt + b'data' + struct.pack('<I', len(body)) + body
    if root is not None:
        t = tune_cents; r = root
        if t < 0: r -= 1; t += 100.0
        frac = int(round(t / 100.0 * 4294967296.0)) & 0xFFFFFFFF
        sm = struct.pack('<9I', 0, 0, int(round(1e9 / rate)), r, frac, 0, 0, 1 if loop else 0, 0)
        if loop: sm += struct.pack('<6I', 0, 0, loop[0], loop[1] - 1, 0, 0)
        chunks += b'smpl' + struct.pack('<I', len(sm)) + sm
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 4 + len(chunks)) + b'WAVE' + chunks)

# ---------------------------------------------------------------------------------------------------------- resampling
def resample(x, src, dst):
    """Band-limited conversion of the float list x from src Hz to dst Hz (dst <= src): windowed sinc."""
    if src == dst: return list(x)
    ratio = src / dst
    n_out = max(1, int(len(x) / ratio))
    cut = 0.46 / ratio                                  # cycles per source sample
    half = max(8, int(8 * ratio))
    n = len(x)
    out = []
    for i in range(n_out):
        t = i * ratio
        c = int(t)
        acc = 0.0; wsum = 0.0
        for k in range(c - half + 1, c + half + 1):
            d = k - t
            win = 0.5 + 0.5 * math.cos(math.pi * d / half)
            if d == 0: s = 2 * cut
            else: s = math.sin(2 * math.pi * cut * d) / (math.pi * d)
            wgt = s * win
            wsum += wgt
            if 0 <= k < n: acc += x[k] * wgt
        out.append(acc / wsum if wsum else 0.0)
    return out

def quantize(x):
    peak = max(abs(v) for v in x)
    if peak < 1e-9:
        raise BankError("a sample is completely silent")
    sc = 127.0 / peak
    return [max(-127, min(127, int(round(v * sc)))) for v in x]

# ------------------------------------------------------------------------------------------------- bank.txt parsing
def tokenize(line):
    out = []; cur = ''; inq = False; have = False
    for ch in line:
        if inq:
            if ch == '"': inq = False
            else: cur += ch
        elif ch == '"': inq = True; have = True
        elif ch == ';': break
        elif ch in ' \t\r\n':
            if cur or have: out.append(cur); cur = ''; have = False
        else: cur += ch
    if inq: raise BankError('a quotation mark is not closed')
    if cur or have: out.append(cur)
    return out

def parse_ms(opt, v):
    try: ms = float(v)
    except ValueError: raise BankError("%s must be a number of milliseconds, found '%s'" % (opt, v))
    if ms < 0 or ms > MAX_ATTACK_MS:
        raise BankError("%s=%s is out of range (0..%d ms)" % (opt, v, MAX_ATTACK_MS))
    return int(round(ms * AUDIO_RATE / (1000.0 * TICK_SAMPLES)))

class Bank:
    def __init__(self):
        self.name = 'Moonboy bank'; self.license = ''; self.credits = []; self.maxrate = AUDIO_RATE
        self.insts = {}            # number -> dict(name, attack, decay, sustain, release, flags, zones=[(lo, hi, path, opts)], line)

def parse_bank(dirpath):
    bp = os.path.join(dirpath, 'bank.txt')
    try: lines = open(bp, encoding='utf-8').read().split('\n')
    except OSError as e: raise BankError("cannot read %s: %s" % (bp, e.strerror))
    b = Bank(); cur = None
    for ln, line in enumerate(lines, 1):
        def fail(msg): raise BankError("bank.txt line %d: %s" % (ln, msg))
        try: t = tokenize(line)
        except BankError as e: fail(str(e))
        if not t: continue
        kw = t[0].lower()
        try:
            if kw == 'bank' and len(t) == 2: b.name = t[1]
            elif kw == 'license' and len(t) == 2: b.license = t[1]
            elif kw == 'credit' and len(t) == 2: b.credits.append(t[1])
            elif kw == 'maxrate' and len(t) == 2:
                if not re.fullmatch(r'\d+', t[1]) or not 2000 <= int(t[1]) <= 22050: fail("maxrate must be a number from 2000 to 22050")
                b.maxrate = int(t[1])
            elif kw == 'instrument':
                if len(t) < 3 or not re.fullmatch(r'\d+', t[1]): fail('write: instrument NUMBER "Name" attack=.. decay=.. sustain=.. release=..')
                n = int(t[1])
                if n >= MAX_INST: fail("instrument numbers are 0..%d" % (MAX_INST - 1))
                if n in b.insts: fail("instrument %d is defined twice" % n)
                name = t[2]
                if not name or len(name) > 23 or not all(32 <= ord(c) < 127 for c in name): fail("the name must be 1..23 plain ASCII characters")
                cur = dict(name=name, attack=0, decay=0, sustain=100, release=DEFAULT_RELEASE, flags=0, zones=[], line=ln)
                for o in t[3:]:
                    if o.lower() == 'oneshot': cur['flags'] |= 1; continue
                    m = re.fullmatch(r'(attack|decay|release|sustain)=(.+)', o, re.I)
                    if not m: fail("unknown option '%s' (attack= decay= sustain= release= oneshot)" % o)
                    k, v = m.group(1).lower(), m.group(2)
                    if k == 'sustain':
                        if not re.fullmatch(r'\d+', v) or int(v) > 100: fail("sustain must be a level in percent, 0..100")
                        cur['sustain'] = int(v)
                    else: cur[k] = parse_ms(k, v)
                b.insts[n] = cur
            elif kw == 'zone':
                if cur is None: fail("a zone must come after an instrument line")
                if len(t) < 3: fail("write: zone LOW-HIGH file.wav [root=..] [loop=..] [tune=..] [rate=..]")
                parts = re.fullmatch(r'([A-Ga-g][#b]?-?\d+|\d+)(?:-([A-Ga-g][#b]?-?\d+|\d+))?', t[1])
                if not parts: fail("keys must look like C1-B3 (or one key, C4)")
                lo = parse_key(parts.group(1)); hi = parse_key(parts.group(2)) if parts.group(2) else lo
                if hi < lo: fail("the low key must not be above the high key")
                opts = {}
                for o in t[3:]:
                    m = re.fullmatch(r'(root|loop|tune|rate)=(.+)', o, re.I)
                    if not m: fail("unknown zone option '%s' (root= loop= tune= rate=)" % o)
                    opts[m.group(1).lower()] = m.group(2)
                cur['zones'].append((lo, hi, t[2], opts, ln))
            else: fail("unknown line starting with '%s'" % t[0])
        except BankError as e:
            if str(e).startswith('bank.txt line'): raise
            fail(str(e))
    if not b.insts: raise BankError("bank.txt defines no instruments")
    return b

# ------------------------------------------------------------------------------------------------------------ build
class Sample:
    def __init__(self, data, length, ls, le, rate, root):
        self.data = data; self.length = length; self.ls = ls; self.le = le; self.rate = rate; self.root = root

def build_bank(dirpath):
    b = parse_bank(dirpath)
    wav_cache = {}; data_cache = {}; samples = []; sample_idx = {}; zones = []; insts = []
    max_n = max(b.insts)
    for n in range(max_n + 1):
        it = b.insts.get(n)
        if not it:
            insts.append(dict(name='', first=0, nz=0, attack=0, decay=0, sustain=0, release=0, flags=0)); continue
        first = len(zones); zs = []
        for lo, hi, path, opts, ln in it['zones']:
            def fail(msg): raise BankError("bank.txt line %d (instrument %d '%s'): %s" % (ln, n, it['name'], msg))
            full = os.path.join(dirpath, path)
            try:
                if full not in wav_cache: wav_cache[full] = read_wav(full)
            except BankError as e: fail(str(e))
            w = wav_cache[full]
            root = parse_key(opts['root'], 'root') if 'root' in opts else w.root
            if root is None: fail("'%s' has no root key (no 'smpl' chunk): add root=C4 to the zone" % path)
            tune = float(opts['tune']) if 'tune' in opts else w.tune
            if 'loop' in opts:
                lv = opts['loop'].lower()
                if lv == 'none': loop = None
                else:
                    m = re.fullmatch(r'(\d+)-(\d+)', lv)
                    if not m: fail("loop must be loop=none or loop=START-END in frames of the WAV file")
                    loop = (int(m.group(1)), int(m.group(2)))
            else: loop = w.loop
            if loop and not (0 <= loop[0] < loop[1] <= len(w.data)):
                fail("the loop %d-%d does not fit inside the %d frames of '%s'" % (loop[0], loop[1], len(w.data), path))
            tgt = w.rate
            if 'rate' in opts:
                if not re.fullmatch(r'\d+', opts['rate']) or int(opts['rate']) < 2000: fail("rate must be a number of Hz, 2000 or more")
                tgt = min(w.rate, int(opts['rate']))
            tgt = min(tgt, b.maxrate)
            dk = (full, tgt, bool(loop))
            if dk not in data_cache:
                x = resample(w.data, w.rate, tgt) if tgt != w.rate else list(w.data)
                if len(x) > MAX_FRAMES: fail("'%s' is %d frames long at %d Hz; the limit is %d. Trim it or give it a lower rate=" % (path, len(x), tgt, MAX_FRAMES))
                if not loop:                                        # a sample that is not looped ends in silence, so its end can never click
                    nf = min(64, len(x) // 4)
                    for i in range(nf): x[len(x) - 1 - i] *= i / nf
                try: data_cache[dk] = quantize(x)
                except BankError as e: fail("'%s': %s" % (path, e))
            q = data_cache[dk]
            ls = le = 0
            if loop:
                f = tgt / w.rate
                ls = int(round(loop[0] * f)); le = int(round(loop[1] * f)); le = min(le, len(q))
                if le - ls < 2: fail("the loop of '%s' is shorter than 2 frames once stored at %d Hz" % (path, tgt))
            play_rate = int(round(tgt * 2.0 ** (tune / 1200.0)))
            if not 1000 <= play_rate <= 65535: fail("the playback rate %d Hz of '%s' is out of range" % (play_rate, path))
            if (it['flags'] & 1) and loop: fail("'oneshot' cannot be used with a looped sample ('%s'): it would never end" % path)
            sk = (dk, root, ls, le, play_rate)
            if sk not in sample_idx:
                sample_idx[sk] = len(samples); samples.append(Sample(dk, len(q), ls, le, play_rate, root))
            zs.append((lo, hi, sample_idx[sk], path, ln))
        zs.sort()
        for a, c in zip(zs, zs[1:]):
            if c[0] <= a[1]:
                raise BankError("bank.txt line %d: instrument %d '%s': the zones for '%s' and '%s' overlap (keys %s..%s)" % (c[4], n, it['name'], a[3], c[3], note_name(c[0]), note_name(min(a[1], c[1]))))
        if len(zs) > MAX_ZONES_PER_INST: raise BankError("instrument %d has %d zones; the limit is %d" % (n, len(zs), MAX_ZONES_PER_INST))
        for lo, hi, si, _, _ in zs: zones.append((lo, hi, si))
        insts.append(dict(name=it['name'], first=first, nz=len(zs), attack=it['attack'], decay=it['decay'], sustain=it['sustain'], release=it['release'], flags=it['flags']))
    if len(samples) > MAX_SAMPLES: raise BankError("the bank has %d samples; the limit is %d" % (len(samples), MAX_SAMPLES))
    if len(zones) > MAX_ZONES: raise BankError("the bank has %d zones; the limit is %d" % (len(zones), MAX_ZONES))
    used = {s.data for s in samples}
    total = sum(len(data_cache[k]) for k in used)
    if total > MAX_BYTES:
        raise BankError("the sample data is %d bytes; the budget is %d bytes (%d KB). Lower the rates, shorten the samples or drop instruments." % (total, MAX_BYTES, MAX_BYTES // 1024))
    return b, insts, zones, samples, data_cache, total

def emit_c(b, insts, zones, samples, data_cache):
    c = ['/* GENERATED by tools/make_soundbank.py from data/soundbank/ - do not edit by hand. */',
         '/* Bank: %s */' % b.name.replace('*/', '* /'), '#include "mb_soundbank.h"', '']
    keys = []
    for s in samples:
        if s.data not in keys: keys.append(s.data)
    for i, k in enumerate(keys):
        d = data_cache[k]
        c.append('static const int8_t smp_data_%d[%d] = {' % (i, len(d)))
        for j in range(0, len(d), 32): c.append(','.join(str(v) for v in d[j:j + 32]) + ',')
        c.append('};')
    c.append('')
    c.append('static const mb_sample_t samples[%d] = {' % len(samples))
    for s in samples:
        c.append('    {smp_data_%d, %d, %d, %d, %d, %d},' % (keys.index(s.data), s.length, s.ls, s.le, s.rate, s.root))
    c.append('};')
    c.append('static const mb_zone_t zones[%d] = {' % len(zones))
    for lo, hi, si in zones: c.append('    {%d, %d, %d},' % (lo, hi, si))
    c.append('};')
    c.append('static const mb_inst_t insts[%d] = {' % len(insts))
    for it in insts:
        c.append('    {"%s", %d, %d, %d, %d, %d, %d, %d},' % (it['name'], it['first'], it['nz'], it['attack'], it['decay'], it['sustain'], it['release'], it['flags']))
    c.append('};')
    c.append('const mb_soundbank_t mb_soundbank = {%d, %d, %d, insts, zones, samples};' % (len(insts), len(zones), len(samples)))
    return '\n'.join(c) + '\n'

def emit_blob(b, insts, zones, samples, data_cache):
    """The same bank, packed for a cart to carry (core/mb_bankblob.c reads this).

    The console holds a cart whole and points straight into it, so a soundfont inside one costs its
    own bytes and nothing else - no copy, no streaming buffer. What changes from the C version is
    that pointers become offsets: this is written on a PC and read on a console, and a pointer
    written on one means nothing on the other."""
    import struct
    HDR = 40
    keys = []
    for smp in samples:
        if smp.data not in keys: keys.append(smp.data)
    pcm = bytearray(); at = {}
    for k in keys:
        at[k] = len(pcm)
        pcm += bytes((v & 0xFF) for v in data_cache[k])

    names = bytearray()
    for it in insts:
        names += it['name'].encode('utf-8', 'replace') + b'\0'

    t_inst = bytearray()
    for it in insts:
        t_inst += struct.pack('<HBBBBBBHH', it['first'], it['nz'], it['attack'] & 0xFF,
                              it['decay'] & 0xFF, it['sustain'] & 0xFF, it['release'] & 0xFF,
                              it['flags'] & 0xFF, 0, 0)
    t_zone = bytearray()
    for lo, hi, si in zones:
        t_zone += struct.pack('<BBHB', lo, hi, si, 0)
    t_smp = bytearray()
    for smp in samples:
        t_smp += struct.pack('<IHHHHBB', at[smp.data], smp.length, smp.ls, smp.le, smp.rate, smp.root, 0)

    for nm, t, w in (("instrument", t_inst, 12), ("zone", t_zone, 5), ("sample", t_smp, 14)):
        n = len(insts) if nm == "instrument" else (len(zones) if nm == "zone" else len(samples))
        if n and len(t) != n * w:
            raise BankError("internal: the %s table packed to %d bytes, not %d x %d - core/mb_bankblob.c "
                            "reads fixed widths and would read nonsense" % (nm, len(t), n, w))

    off_i = HDR
    off_z = off_i + len(t_inst)
    off_s = off_z + len(t_zone)
    off_n = off_s + len(t_smp)
    off_p = off_n + len(names)
    head = b'MBSF' + struct.pack('<HHHHHHIIIIII', 1, 0, len(insts), len(zones), len(samples), 0,
                                 off_i, off_z, off_s, off_p, off_n, len(names))
    if len(head) != HDR:
        raise BankError("internal: the soundfont header packed to %d bytes, not %d" % (len(head), HDR))
    return bytes(head + t_inst + t_zone + t_smp + names + pcm)

def ranges_text(zs):
    ks = sorted(zs)
    out = []; a = b_ = None
    for lo, hi in ks:
        if a is None: a, b_ = lo, hi
        elif lo <= b_ + 1: b_ = max(b_, hi)
        else: out.append((a, b_)); a, b_ = lo, hi
    if a is not None: out.append((a, b_))
    return ', '.join(note_name(x) if x == y else '%s-%s' % (note_name(x), note_name(y)) for x, y in out)

def ticks_ms(t): return int(round(t * 1000.0 * TICK_SAMPLES / AUDIO_RATE))

def emit_md(b, insts, zones, samples, data_cache, total):
    m = ['# Moonboy instrument bank', '',
         '*Generated by `tools/make_soundbank.py` from the bank definition named below. Do not edit by hand.*', '',
         '**A game brings its own instruments.** This is not like the 50 palettes, which are fixed in the',
         'console and which a game may not change. The console carries three - Concert Harp (6), Marimba (19),',
         'Vibraphone (20) - because that is what its own menus need. Everything a game plays travels with the',
         'game, in its cart, as `bank.mbsf`.', '',
         'This file lists `data/soundfonts/default.mbsf`, the soundfont the Moon Studio editor starts every project with.',
         'On export the editor trims it in C to the instruments the project\'s sounds use, keeping their original',
         'numbers, and writes that as the cart\'s `bank.mbsf` (a project with no sounds writes none). The full',
         'set is 1,108 KB of a 5 MB cart, and a game needing twelve instruments should not carry forty-eight.', '',
         'A cart that asks for an instrument it did not bring is refused, with a message naming the call. A cart',
         'with no `bank.mbsf` falls back to the console\'s three.', '',
         '- In a sound effect (`sfx.txt`): `sfx 3 inst=%d speed=6` and then notes, for example `C4 E4 G4`.' % (next(i for i, it in enumerate(insts) if it['nz'])),
         '- Straight from Lua: `inote(instrument, midi_note, frames [, volume])`, for example `inote(3, 60, 30)` plays middle C for half a second.',
         '- Notes in an sfx run from C1 to D#6 (MIDI 24..87); `inote` takes any MIDI note 0..127. C4 = 60 = middle C, A4 = 69 = 440 Hz.',
         '- An instrument only sounds on keys its zones cover; a key outside them is silent.', '',
         '**Soundfont:** %s' % b.name, '']
    m += ['> **Instrument numbers are part of a game\'s compatibility, not just a label.** A cart stores',
          '> the number, never the sound, so a game and the soundfont it shipped with belong together.',
          '> Keep them together and nothing can drift; swap in a soundfont with a different order and',
          '> every note changes instrument. For the same reason the console\'s own three kept their',
          '> original numbers when the built-in bank was cut back: 6, 19 and 20 are what they always were.', '']
    if b.license: m += ['**Licence of the bank:** %s' % b.license, '']
    for cr in b.credits: m.append('- Credit: %s' % cr)
    if b.credits: m.append('')
    m += ['| No. | Name | Keys that sound | Attack | Decay | Sustain | Release | Kind | Sample data |', '|---:|---|---|---:|---:|---:|---:|---|---:|']
    for n, it in enumerate(insts):
        if not it['nz']: continue
        zs = [(zones[it['first'] + j][0], zones[it['first'] + j][1]) for j in range(it['nz'])]
        sz = set(zones[it['first'] + j][2] for j in range(it['nz']))
        loops = any(samples[s].le for s in sz)
        kind = 'plays to its end' if it['flags'] & 1 else ('sustains (loop)' if loops else 'one sample, fades out')
        size = sum(len(data_cache[k]) for k in {samples[s].data for s in sz})
        m.append('| %d | %s | %s | %d ms | %d ms | %d %% | %d ms | %s | %.1f KB |' % (n, it['name'], ranges_text(zs), ticks_ms(it['attack']), ticks_ms(it['decay']), it['sustain'], ticks_ms(it['release']), kind, size / 1024.0))
    m += ['', 'Total sample data: %.1f KB (%d samples, %d zones, %d instruments; budget %d KB).' % (total / 1024.0, len(samples), len(zones), sum(1 for it in insts if it['nz']), MAX_BYTES // 1024), '',
          'Attack, decay and release are shown in milliseconds, rounded to the engine\'s 8.3 ms tick. "Sustain" is the level the note holds at after the decay.', '']
    return '\n'.join(m)

def cmd_build(args):
    d = os.path.abspath(args.dir or os.path.join(ROOT, 'data', 'soundbank'))
    b, insts, zones, samples, data_cache, total = build_bank(d)
    if args.blob:
        # A soundfont for a cart to carry, rather than a bank compiled into the console.
        blob = emit_blob(b, insts, zones, samples, data_cache)
        with open(args.blob, 'wb') as f: f.write(blob)
        print("wrote %s: %d instruments, %d zones, %d samples, %.1f KB"
              % (args.blob, len(insts), len(zones), len(samples), len(blob) / 1024.0))
        if args.md:
            md = emit_md(b, insts, zones, samples, data_cache, total)
            if args.check:
                have = open(args.md).read() if os.path.exists(args.md) else ''
                if have != md:
                    print("%s is out of date: run tools/make_default_soundfont.sh" % args.md); return 1
                print("%s is current" % args.md); return 0
            with open(args.md, 'w') as f: f.write(md)
            print("wrote %s" % args.md)
        return 0
    cfile = emit_c(b, insts, zones, samples, data_cache); mfile = emit_md(b, insts, zones, samples, data_cache, total)
    if args.out:                                           # experiments: write somewhere else and leave the console's own bank alone
        os.makedirs(args.out, exist_ok=True)
        cp = os.path.join(args.out, 'mb_soundbank.c'); mp = os.path.join(args.out, 'INSTRUMENTS.md')
    else:
        cp = os.path.join(ROOT, 'core', 'mb_soundbank.c')
        # Two banks, two docs. This one is the console's own - three instruments for its own menus -
        # and the list a game developer picks from is the default soundfont's, written by
        # tools/make_default_soundfont.sh into docs/INSTRUMENTS.md.
        mp = args.md if args.md else os.path.join(ROOT, 'docs', 'CONSOLE_SOUNDS.md')
    if args.check:
        ok = True
        for p, txt in ((cp, cfile), (mp, mfile)):
            try: cur = open(p, encoding='utf-8').read()
            except OSError: cur = None
            if cur != txt:
                print("%s is out of date: run  python3 tools/make_soundbank.py build" % os.path.relpath(p, ROOT)); ok = False
        if ok: print("soundbank files are up to date")
        return 0 if ok else 1
    open(cp, 'w', encoding='utf-8', newline='\n').write(cfile); open(mp, 'w', encoding='utf-8', newline='\n').write(mfile)
    rel = lambda p: os.path.relpath(p, ROOT) if os.path.abspath(p).startswith(ROOT) else p
    print("wrote %s and %s: %d instruments, %d zones, %d samples, %.1f KB of sample data (budget %d KB)" %
          (rel(cp), rel(mp), sum(1 for it in insts if it['nz']), len(zones), len(samples), total / 1024.0, MAX_BYTES // 1024))
    return 0

# ----------------------------------------------------------------------------------------------------------- SF2 import
def riff_chunks(raw, pos, end):
    while pos + 8 <= end:
        cid = raw[pos:pos + 4]; size = struct.unpack_from('<I', raw, pos + 4)[0]
        if cid in (b'LIST', b'RIFF'):
            yield cid, raw[pos + 8:pos + 12], pos + 12, pos + 8 + size
        else:
            yield cid, None, pos + 8, pos + 8 + size
        pos += 8 + size + (size & 1)

class SF2:
    pass

def parse_sf2(path):
    try: raw = open(path, 'rb').read()
    except OSError as e: raise BankError("cannot read '%s': %s" % (path, e.strerror))
    if raw[:4] != b'RIFF' or raw[8:12] != b'sfbk': raise BankError("'%s' is not a SoundFont 2 (.sf2) file" % path)
    s = SF2(); s.smpl = None; tabs = {}
    for cid, lt, a, e in riff_chunks(raw, 12, len(raw)):
        if cid != b'LIST': continue
        for c2, _, a2, e2 in riff_chunks(raw, a, e):
            if lt == b'sdta' and c2 == b'smpl': s.smpl = raw[a2:e2]
            elif lt == b'pdta': tabs[c2] = raw[a2:e2]
    if s.smpl is None: raise BankError("'%s' has no 16-bit sample data (SF3/compressed soundfonts are not supported)" % path)
    for need in (b'phdr', b'pbag', b'pgen', b'inst', b'ibag', b'igen', b'shdr'):
        if need not in tabs: raise BankError("'%s' is damaged: no %s chunk" % (path, need.decode()))
    def recs(name, fmt):
        sz = struct.calcsize(fmt); t = tabs[name]
        return [struct.unpack_from(fmt, t, i * sz) for i in range(len(t) // sz)]
    s.phdr = recs(b'phdr', '<20sHHHIII'); s.pbag = recs(b'pbag', '<HH')
    s.pgen_raw = recs(b'pgen', '<HBB'); s.igen_raw = recs(b'igen', '<HBB')
    s.inst = recs(b'inst', '<20sH'); s.ibag = recs(b'ibag', '<HH'); s.igen = recs(b'igen', '<Hh'); s.pgen = recs(b'pgen', '<Hh')
    s.shdr = recs(b'shdr', '<20sIIIIIBbHH')
    return s

def zname(b):
    return b.split(b'\0')[0].decode('latin-1').strip()

def gen_zones(bags, gens, gens_raw, first, last, terminal_op):
    """Split a preset's / instrument's bags into (global_gens, [zone_gens]); each gens is dict op -> signed value, with ranges as (lo, hi)."""
    glob = {}; zs = []
    for bi in range(first, last):
        g = {}
        for gi in range(bags[bi][0], bags[bi + 1][0]):
            op, v = gens[gi]; _, lo, hi = gens_raw[gi]
            g[op] = (lo, hi) if op in (43, 44) else (v & 0xFFFF if op in (41, 53) else v)
        if terminal_op in g: zs.append(g)
        elif bi == first: glob = g
    return glob, zs

def tc_ms(tc):
    if tc <= -12000: return 0.0
    return 1000.0 * 2.0 ** (tc / 1200.0)

def cmd_import(args):
    sf = parse_sf2(args.file)
    presets = []
    for i in range(len(sf.phdr) - 1):
        nm, prog, bank, bag, _, _, _ = sf.phdr[i]
        presets.append((zname(nm), prog, bank, i))
    if args.list:
        print("%d presets in %s (bank:preset  name):" % (len(presets), args.file))
        for nm, prog, bank, i in presets: print("  %3d:%-3d  %s" % (bank, prog, nm))
        return 0
    if not args.outdir: raise BankError("give an output folder: import-sf2 FILE.sf2 OUTDIR")
    # which presets become which instrument numbers
    maps = []
    if args.map:
        for m in args.map:
            mm = re.fullmatch(r'(\d+):(\d+)=(\d+)', m)
            if not mm: raise BankError("--map must look like 0:5=3 (bank 0, preset 5 becomes instrument 3)")
            maps.append(tuple(int(v) for v in mm.groups()))
        chosen = []
        for bank, prog, inst in maps:
            hit = [p for p in presets if p[2] == bank and p[1] == prog]
            if not hit: raise BankError("the file has no preset %d:%d (use --list)" % (bank, prog))
            chosen.append((hit[0], inst))
    elif args.gm:
        chosen = [(p, p[1]) for p in presets if p[2] == 0]
        dr = [p for p in presets if p[2] == 128 and p[1] == 0] or [p for p in presets if p[2] == 128]
        if dr:
            clash = [c for c in chosen if c[1] == 127]
            chosen = [c for c in chosen if c[1] != 127]
            chosen.append((dr[0], 127))
            print("note: instrument 127 is the drum kit '%s' (bank 128)%s" % (dr[0][0], " and replaces General MIDI program 127 '%s'" % clash[0][0][0] if clash else ""))
    else:
        chosen = [(p, k) for k, p in enumerate(presets)]
    if any(inst >= MAX_INST for _, inst in chosen) or len(chosen) > MAX_INST:
        raise BankError("Moonboy has %d instruments: choose fewer presets or use --map" % MAX_INST)
    if len({inst for _, inst in chosen}) != len(chosen): raise BankError("two presets map to the same instrument number")
    os.makedirs(os.path.join(args.outdir, 'samples'), exist_ok=True)
    wav_written = {}; lines = []; notes = []
    lines += ['; Imported from %s by tools/make_soundbank.py import-sf2. Edit freely, then run: python3 tools/make_soundbank.py build %s' % (os.path.basename(args.file), args.outdir),
              'bank "Imported: %s"' % os.path.splitext(os.path.basename(args.file))[0].replace('"', ''),
              'license "UNSET: put the licence of this soundfont here"', 'maxrate 22050', '']
    smpl = sf.smpl
    for (pname, prog, bank, pi), inst_no in sorted(chosen, key=lambda x: x[1]):
        pfirst = sf.phdr[pi][3]; plast = sf.phdr[pi + 1][3]
        pglob, pzones = gen_zones(sf.pbag, sf.pgen, sf.pgen_raw, pfirst, plast, 41)
        zone_out = []        # (lo, hi, key tuple for dedupe, wavfile, root, loop, tune, env tuple)
        for pz in pzones:
            pg = dict(pglob); pg.update(pz)
            instn = pg[41]
            if instn >= len(sf.inst) - 1: continue
            ifirst = sf.inst[instn][1]; ilast = sf.inst[instn + 1][1]
            iglob, izones = gen_zones(sf.ibag, sf.igen, sf.igen_raw, ifirst, ilast, 53)
            for iz in izones:
                ig = dict(iglob); ig.update(iz)
                kr = [(0, 127)]
                for src in (pglob, pz, iglob, iz):
                    if 43 in src: kr.append(src[43])
                lo = max(a for a, _ in kr); hi = min(b for _, b in kr)
                vr = [(0, 127)]
                for src in (pglob, pz, iglob, iz):
                    if 44 in src: vr.append(src[44])
                vlo = max(a for a, _ in vr); vhi = min(b for _, b in vr)
                if lo > hi or not (vlo <= 100 <= vhi): continue
                sid = ig[53]
                if sid >= len(sf.shdr) - 1: continue
                nm, st, en, sl, el, rate, pitch, corr, link, typ = sf.shdr[sid]
                if typ & 0x8000: notes.append("skipped a ROM sample in '%s'" % pname); continue
                if typ == 2: continue                       # right half of a stereo pair: the left half is used
                add = lambda op, d=0: ig.get(op, d) + pg.get(op, 0)
                s0 = st + ig.get(0, 0) + ig.get(4, 0) * 32768; e0 = en + ig.get(1, 0) + ig.get(12, 0) * 32768
                if e0 <= s0 or e0 * 2 > len(smpl): notes.append("skipped a damaged sample in '%s'" % pname); continue
                mode = ig.get(54, 0) & 3
                loop = None
                if mode in (1, 3) and bank != 128:                  # drum kits play each hit to its end, whatever the file says about loops
                    ls = sl + ig.get(2, 0) + ig.get(45, 0) * 32768 - s0; le = el + ig.get(3, 0) + ig.get(50, 0) * 32768 - s0
                    if 0 <= ls < le <= e0 - s0: loop = (ls, le)
                root = ig.get(58, -1)
                if root < 0 or root > 127: root = pitch if pitch <= 127 else 60
                tune = add(51) * 100 + add(52) + corr
                env = (tc_ms(add(34, -12000)), tc_ms(add(36, -12000)), 100.0 * 10 ** (-max(0, add(37)) / 200.0), tc_ms(add(38, -12000)))
                zone_out.append((lo, hi, sid, s0, e0, root, loop, tune, env, zname(nm)))
        # resolve overlaps: the first zone listed wins every key
        owner = {}
        for zi, z in enumerate(zone_out):
            for k in range(z[0], z[1] + 1): owner.setdefault(k, zi)
        runs = []
        for k in range(128):
            if k in owner:
                if runs and runs[-1][2] == owner[k] and runs[-1][1] == k - 1: runs[-1][1] = k
                else: runs.append([k, k, owner[k]])
        merged = []                                   # neighbouring key ranges that play the very same sample the same way become one zone
        for r in runs:
            za = zone_out[merged[-1][2]] if merged else None; zb = zone_out[r[2]]
            if merged and merged[-1][1] + 1 == r[0] and za[2:8] == zb[2:8]: merged[-1][1] = r[1]
            else: merged.append(list(r))
        runs = merged
        if not runs: notes.append("preset %d:%d '%s' has no usable zones and was skipped" % (bank, prog, pname)); continue
        mid = min(runs, key=lambda r: 0 if r[0] <= 60 <= r[1] else min(abs(r[0] - 60), abs(r[1] - 60)))
        env = zone_out[mid[2]][8]
        clamp = lambda v: min(2000, int(round(v)))
        lines.append('instrument %d "%s" attack=%d decay=%d sustain=%d release=%d%s' % (inst_no, (pname.replace('"', '') or 'Preset')[:23], clamp(env[0]), clamp(env[1]), int(round(min(100, env[2]))), clamp(env[3]), ' oneshot' if bank == 128 else ''))
        for lo, hi, zi in runs:
            lz, hz, sid, s0, e0, root, loop, tune, _, nm = zone_out[zi]
            wk = (sid, s0, e0)
            if wk not in wav_written:
                fn = 'samples/%04d_%s.wav' % (sid, re.sub(r'[^A-Za-z0-9]+', '_', nm).strip('_')[:24] or 'sample')
                a = array.array('h'); a.frombytes(smpl[s0 * 2:e0 * 2])
                if sys.byteorder == 'big': a.byteswap()
                write_wav(os.path.join(args.outdir, fn), sf.shdr[sid][5], [v / 32768.0 for v in a])
                wav_written[wk] = fn
            opts = ' root=%d' % root
            opts += ' loop=%d-%d' % loop if loop else ' loop=none'
            if abs(tune) >= 0.5: opts += ' tune=%d' % int(round(tune))
            lines.append('    zone %s-%s %s%s' % (note_name(lo), note_name(hi), wav_written[wk], opts))
        lines.append('')
    open(os.path.join(args.outdir, 'bank.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
    print("wrote %d instruments and %d WAV files to %s" % (len(chosen), len(wav_written), args.outdir))
    for n in notes[:20]: print("note:", n)
    print("Imported: key ranges, root keys, tuning, loops, volume envelope (attack, decay, sustain, release).")
    print("Remember the console's budget: %d KB of sample data in total (8-bit, at most %d Hz). 'build' tells you the size; if it is over, import fewer instruments (--map) or add rate=11025 to zones." % (MAX_BYTES // 1024, AUDIO_RATE))
    print("Ignored: filters, reverb/chorus, LFOs/vibrato, modulators, panning, velocity layers (the layer for velocity 100 is used), hold/delay,")
    print("and everything stereo (the left channel is used). Now edit bank.txt if you like and run:  python3 tools/make_soundbank.py build %s" % args.outdir)
    return 0

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    b = sub.add_parser('build'); b.add_argument('dir', nargs='?'); b.add_argument('--check', action='store_true'); b.add_argument('--out', help='write the two files into this folder instead (to try a bank without changing the console)')
    b.add_argument('--blob', help='write a packed soundfont for a cart to carry (core/mb_bankblob.c reads it) instead of a bank compiled into the console')
    b.add_argument('--md', help='where to write the instrument list (default docs/CONSOLE_SOUNDS.md for the console bank)')
    i = sub.add_parser('import-sf2'); i.add_argument('file'); i.add_argument('outdir', nargs='?')
    i.add_argument('--gm', action='store_true'); i.add_argument('--map', action='append'); i.add_argument('--list', action='store_true')
    a = ap.parse_args()
    try:
        return cmd_build(a) if a.cmd == 'build' else cmd_import(a)
    except BankError as e:
        print("error: %s" % e, file=sys.stderr); return 1

if __name__ == '__main__':
    sys.exit(main())
