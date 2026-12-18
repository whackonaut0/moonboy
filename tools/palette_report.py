#!/usr/bin/env python3
"""Report the current Moonboy palette library's shade balance.

Reads core/mb_palettes.c (the generated palette source) and prints, for each of the 50
palettes, the five shade RGB values. It also prints shade counts by hue bucket, a
saturated/muted split, per-palette bucket presence, and an over-/under-represented summary.

These are measurements only: no palette is changed or judged here.

Measurement definitions (fixed constants so runs compare like with like):
  * HSV conversion from 0..255 RGB; saturation S = delta / max (0..1), 0 when max = 0.
  * Neutral-grey bucket: S < NEUTRAL_S (0.15); hue is not bucketed for these shades.
  * Hue buckets for S >= NEUTRAL_S, in degrees:
      red      h < 20 or h >= 340
      orange   20 <= h < 50
      yellow   50 <= h < 70
      green    70 <= h < 160
      cyan     160 <= h < 195
      blue     195 <= h < 255
      magenta  255 <= h < 340
  * Saturation split: saturated when S >= SATURATED_S (0.50), otherwise muted
    (the muted count includes neutral-grey shades).
  * Over/under summary compares each of the eight buckets with an equal share of all
    shades (expected = total / 8): over if > 1.5 x expected, under if < 0.5 x expected.

Candidate mode (--candidates PATH):
  Reads a plain-text file of candidate palettes and reports the same measurements for them,
  then prints a side-by-side comparison with the current 50 (bucket counts and shares,
  which buckets the candidates add to or leave thin relative to the current 50, and which
  buckets the candidates over- or under-represent by the same thresholds above).

  Candidate file format (UTF-8 plain text):
    * One palette per line, in the order given.
    * Each palette line has exactly five hex shades, separated by spaces or tabs.
    * Each shade is six hex digits RRGGBB (letters a-f in either case). A leading `#`
      is allowed on every shade: `RRGGBB` and `#RRGGBB` are both accepted.
    * Blank lines are skipped.
    * Comment lines start with `#` (leading spaces allowed) and are skipped. A line is
      first tried as a palette line, so a line of five valid hex shades is always read as
      a palette even when its first shade starts with `#`; any other line starting with
      `#` is a comment.
    * Any other line is an error: the file name and line number are printed and the tool
      exits nonzero.
    * At least one palette is required. Palette names are not read; they are reported as
      `candidate 1`, `candidate 2`, and so on.
    * The over/under thresholds use the candidates' own total (palette count * 5) and the
      same equal-share rule (expected = total / 8, over > 1.5 x, under < 0.5 x).

Usage: python3 tools/palette_report.py [path/to/mb_palettes.c] [--candidates PATH]
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'core', 'mb_palettes.c')
NEUTRAL_S = 0.15
SATURATED_S = 0.50
BUCKETS = ['red', 'orange', 'yellow', 'green', 'cyan', 'blue', 'magenta', 'neutral-grey']


def parse_palettes(path):
    text = open(path, encoding='utf-8').read()
    m = re.search(r'k_rgb\[[^\]]*\]\[[^\]]*\]\[3\]\s*=\s*\{(.*?)\n\};', text, re.S)
    if not m:
        sys.exit(f'{path}: cannot find the k_rgb table')
    rows = []
    for line in m.group(1).splitlines():
        cols = re.findall(r'\{\s*0x([0-9a-fA-F]{2})\s*,\s*0x([0-9a-fA-F]{2})\s*,\s*0x([0-9a-fA-F]{2})\s*\}', line)
        if cols:
            rows.append([tuple(int(v, 16) for v in c) for c in cols])
    mn = re.search(r'k_name\[[^\]]*\]\s*=\s*\{(.*?)\n\};', text, re.S)
    if not mn:
        sys.exit(f'{path}: cannot find the k_name table')
    names = re.findall(r'"((?:[^"\\]|\\.)*)"', mn.group(1))
    if len(rows) != 50:
        sys.exit(f'{path}: expected 50 palettes, found {len(rows)}')
    if len(names) != len(rows):
        sys.exit(f'{path}: found {len(names)} names for {len(rows)} palettes')
    out = []
    for i, (rgb, name) in enumerate(zip(rows, names)):
        if len(rgb) != 5:
            sys.exit(f'{path}: palette {i} has {len(rgb)} shades, expected 5')
        out.append((i, name.replace('\\"', '"').replace('\\\\', '\\'), rgb))
    return out


def parse_candidates(path):
    try:
        lines = open(path, encoding='utf-8').read().splitlines()
    except OSError as e:
        sys.exit(f'{path}: cannot read candidate file: {e}')
    hex_re = re.compile(r'#?[0-9a-fA-F]{6}\Z')
    pals = []
    for lineno, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            continue
        tokens = line.split()
        if len(tokens) == 5 and all(hex_re.match(t) for t in tokens):
            rgb = []
            for t in tokens:
                h = t[1:] if t.startswith('#') else t
                rgb.append((int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)))
            pals.append((len(pals), 'candidate {}'.format(len(pals) + 1), rgb))
            continue
        if line.startswith('#'):
            continue
        sys.exit(f'{path}:{lineno}: expected five hex shades RRGGBB or #RRGGBB separated by '
                 f'spaces or tabs, got: {line!r}')
    if not pals:
        sys.exit(f'{path}: no candidate palettes found')
    return pals


def hsv(rgb):
    r, g, b = (v / 255.0 for v in rgb)
    mx, mn = max(r, g, b), min(r, g, b)
    d = mx - mn
    if d == 0:
        h = 0.0
    elif mx == r:
        h = (60 * ((g - b) / d)) % 360
    elif mx == g:
        h = 60 * (((b - r) / d) + 2)
    else:
        h = 60 * (((r - g) / d) + 4)
    s = 0.0 if mx == 0 else d / mx
    return h, s


def bucket_of(rgb):
    h, s = hsv(rgb)
    if s < NEUTRAL_S:
        return 'neutral-grey'
    if h < 20 or h >= 340:
        return 'red'
    if h < 50:
        return 'orange'
    if h < 70:
        return 'yellow'
    if h < 160:
        return 'green'
    if h < 195:
        return 'cyan'
    if h < 255:
        return 'blue'
    return 'magenta'


def measure(pals):
    counts = {b: 0 for b in BUCKETS}
    presence = {b: 0 for b in BUCKETS}
    sat = muted = 0
    for _i, _name, rgb in pals:
        seen = set()
        for c in rgb:
            b = bucket_of(c)
            counts[b] += 1
            seen.add(b)
            _, s = hsv(c)
            if s >= SATURATED_S:
                sat += 1
            else:
                muted += 1
        for b in seen:
            presence[b] += 1
    total = len(pals) * 5
    expected = total / len(BUCKETS)
    over = [b for b in BUCKETS if counts[b] > 1.5 * expected]
    under = [b for b in BUCKETS if counts[b] < 0.5 * expected]
    balanced = [b for b in BUCKETS if b not in over and b not in under]
    return {
        'counts': counts,
        'presence': presence,
        'sat': sat,
        'muted': muted,
        'total': total,
        'expected': expected,
        'over': over,
        'under': under,
        'balanced': balanced,
    }


def print_palettes(pals):
    print('## Per palette: five shades (shade 1 to shade 5)')
    for i, name, rgb in pals:
        shades = ' '.join('{:02x}{:02x}{:02x}'.format(*c) for c in rgb)
        print('{:2d}  {:<28}  {}'.format(i, name, shades))


def print_balance(pals, st, title):
    total = st['total']
    counts = st['counts']
    presence = st['presence']
    print()
    print(title.format(total=total))
    for b in BUCKETS:
        print('  {:<13} {:3d}  ({:4.1f}%)  in {} of {} palettes'.format(
            b, counts[b], 100.0 * counts[b] / total, presence[b], len(pals)))
    print()
    top = sorted(BUCKETS, key=lambda b: (-counts[b], BUCKETS.index(b)))[:3]
    print('## Top 3 most common shade buckets')
    for b in top:
        print('  {}: {} shades ({:.1f}%)'.format(b, counts[b], 100.0 * counts[b] / total))
    print()
    print('## Saturation split (all {} shades)'.format(total))
    print('  saturated (S >= {:.2f}): {} ({:.1f}%)'.format(SATURATED_S, st['sat'], 100.0 * st['sat'] / total))
    print('  muted     (S <  {:.2f}): {} ({:.1f}%)'.format(SATURATED_S, st['muted'], 100.0 * st['muted'] / total))
    print()
    print('## Over- and under-represented buckets')
    print('  equal share = {} / {} = {:.2f}; over > {:.2f}, under < {:.2f}'
          .format(total, len(BUCKETS), st['expected'], 1.5 * st['expected'], 0.5 * st['expected']))
    print('  over:  ' + (', '.join('{} ({})'.format(b, counts[b]) for b in st['over']) if st['over'] else '(none)'))
    print('  under: ' + (', '.join('{} ({})'.format(b, counts[b]) for b in st['under']) if st['under'] else '(none)'))
    print('  balanced: ' + ', '.join('{} ({})'.format(b, counts[b]) for b in st['balanced']))
    if st['under']:
        print('  notable gaps: ' + ', '.join(st['under']))


def print_comparison(cur, cand):
    cc, nc = cur['counts'], cand['counts']
    ct, nt = cur['total'], cand['total']
    print()
    print('## Side-by-side bucket counts: current 50 vs candidates')
    print('  {:<13} {:>9} {:>8} {:>9} {:>8} {:>9}'.format(
        'bucket', 'current', 'share', 'candidates', 'share', 'delta pp'))
    for b in BUCKETS:
        cs = 100.0 * cc[b] / ct
        ns = 100.0 * nc[b] / nt
        print('  {:<13} {:>9} {:>7.1f}% {:>9} {:>7.1f}% {:>+8.1f}'.format(
            b, cc[b], cs, nc[b], ns, ns - cs))
    print()
    print('## Candidates vs current 50: adds and thin buckets')
    added = [b for b in BUCKETS if 100.0 * nc[b] / nt > 100.0 * cc[b] / ct]
    thin_rel = [b for b in BUCKETS if 100.0 * nc[b] / nt < 100.0 * cc[b] / ct]
    print('  larger share than current (added to): ' + (', '.join(added) if added else '(none)'))
    print('  smaller share than current (left thin): ' + (', '.join(thin_rel) if thin_rel else '(none)'))
    print('  candidates over equal-share band (> 1.5 x expected): '
          + (', '.join('{} ({})'.format(b, nc[b]) for b in cand['over']) if cand['over'] else '(none)'))
    print('  candidates under equal-share band (< 0.5 x expected, thin): '
          + (', '.join('{} ({})'.format(b, nc[b]) for b in cand['under']) if cand['under'] else '(none)'))


def main():
    ap = argparse.ArgumentParser(description='Measure the Moonboy palette shade balance.')
    ap.add_argument('source', nargs='?', default=SRC,
                    help='path to mb_palettes.c (default: core/mb_palettes.c)')
    ap.add_argument('--candidates', metavar='PATH', default=None,
                    help='plain-text file of candidate palettes (five hex shades per line)')
    args = ap.parse_args()

    path = args.source
    pals = parse_palettes(path)
    cur = measure(pals)

    print(f'# Moonboy palette shade report')
    print(f'# source: {os.path.relpath(path, ROOT).replace(os.sep, "/")}  palettes={len(pals)}  shades={len(pals) * 5}')
    print('# definitions: neutral-grey S<{:.2f}; saturated S>={:.2f}; muted S<{:.2f} (includes neutral-grey)'
          .format(NEUTRAL_S, SATURATED_S, SATURATED_S))
    print()
    print_palettes(pals)
    print_balance(pals, cur, '## Shade counts by hue bucket (all {total} shades)')

    if args.candidates is not None:
        cand_pals = parse_candidates(args.candidates)
        cand = measure(cand_pals)
        print()
        print('# Moonboy palette candidate report')
        print(f'# candidates: {os.path.relpath(args.candidates, ROOT).replace(os.sep, "/")}  '
              f'palettes={len(cand_pals)}  shades={len(cand_pals) * 5}')
        print('# definitions: same as above (neutral-grey S<{:.2f}; saturated S>={:.2f}; muted S<{:.2f})'
              .format(NEUTRAL_S, SATURATED_S, SATURATED_S))
        print()
        print_palettes(cand_pals)
        print_balance(cand_pals, cand, '## Candidate shade counts by hue bucket (all {total} shades)')
        print_comparison(cur, cand)


if __name__ == '__main__':
    main()
