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
    250 shades (expected = total / 8): over if > 1.5 x expected, under if < 0.5 x expected.

Usage: python3 tools/palette_report.py [path/to/mb_palettes.c]
"""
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


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else SRC
    pals = parse_palettes(path)
    counts = {b: 0 for b in BUCKETS}
    presence = {b: 0 for b in BUCKETS}
    sat = muted = 0

    print(f'# Moonboy palette shade report')
    print(f'# source: {os.path.relpath(path, ROOT).replace(os.sep, "/")}  palettes={len(pals)}  shades={len(pals) * 5}')
    print('# definitions: neutral-grey S<{:.2f}; saturated S>={:.2f}; muted S<{:.2f} (includes neutral-grey)'
          .format(NEUTRAL_S, SATURATED_S, SATURATED_S))
    print()
    print('## Per palette: five shades (shade 1 to shade 5)')
    for i, name, rgb in pals:
        shades = ' '.join('{:02x}{:02x}{:02x}'.format(*c) for c in rgb)
        print('{:2d}  {:<28}  {}'.format(i, name, shades))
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
    print()
    print('## Shade counts by hue bucket (all {} shades)'.format(total))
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
    print('  saturated (S >= {:.2f}): {} ({:.1f}%)'.format(SATURATED_S, sat, 100.0 * sat / total))
    print('  muted     (S <  {:.2f}): {} ({:.1f}%)'.format(SATURATED_S, muted, 100.0 * muted / total))
    print()
    print('## Over- and under-represented buckets')
    print('  equal share = {} / {} = {:.2f}; over > {:.2f}, under < {:.2f}'
          .format(total, len(BUCKETS), expected, 1.5 * expected, 0.5 * expected))
    over = [b for b in BUCKETS if counts[b] > 1.5 * expected]
    under = [b for b in BUCKETS if counts[b] < 0.5 * expected]
    balanced = [b for b in BUCKETS if b not in over and b not in under]
    print('  over:  ' + (', '.join('{} ({})'.format(b, counts[b]) for b in over) if over else '(none)'))
    print('  under: ' + (', '.join('{} ({})'.format(b, counts[b]) for b in under) if under else '(none)'))
    print('  balanced: ' + ', '.join('{} ({})'.format(b, counts[b]) for b in balanced))
    if under:
        print('  notable gaps: ' + ', '.join(under))


if __name__ == '__main__':
    main()
