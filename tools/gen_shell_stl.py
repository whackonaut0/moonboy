#!/usr/bin/env python3
"""Generate the printable Moonboy shell from tools/shell_dims.py.

Writes hardware/moonboy-shell-front.stl and hardware/moonboy-shell-back.stl. Every opening comes from the same
numbers the emulator draws, so the picture on screen and the part on the printer cannot disagree.

Printed face-down, no supports: z = 0 is the outer face and every opening is a straight cut through it.
"""
import math, os, sys
import numpy as np
from shapely.geometry import Polygon, box
from shapely.geometry import LineString
from shapely.ops import unary_union
from shapely import affinity
import trimesh

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import shell_dims as d

WALL = 2.0          # side wall thickness
BACK_DEPTH = 6.0    # how deep the back tray is
SEG = 48            # segments in a full circle

def arc(cx, cy, r, a0, a1, n):
    return [(cx + r * math.cos(a0 + (a1 - a0) * i / n), cy + r * math.sin(a0 + (a1 - a0) * i / n))
            for i in range(n + 1)]

def rrect(x0, y0, x1, y1, r):
    """Rounded rectangle. r is one radius or four, anticlockwise from the bottom-left."""
    rr = [r] * 4 if isinstance(r, (int, float)) else list(r)
    lim = min(x1 - x0, y1 - y0) / 2
    rr = [max(0.0, min(v, lim)) for v in rr]
    h = math.pi / 2
    p = []
    p += arc(x0 + rr[0], y0 + rr[0], rr[0], 2 * h, 3 * h, max(2, int(SEG * rr[0] / 10) + 2))   # bottom-left
    p += arc(x1 - rr[1], y0 + rr[1], rr[1], 3 * h, 4 * h, max(2, int(SEG * rr[1] / 10) + 2))   # bottom-right
    p += arc(x1 - rr[2], y1 - rr[2], rr[2], 0.0,   1 * h, max(2, int(SEG * rr[2] / 10) + 2))   # top-right
    p += arc(x0 + rr[3], y1 - rr[3], rr[3], 1 * h, 2 * h, max(2, int(SEG * rr[3] / 10) + 2))   # top-left
    return Polygon(p)

def centred(cx, cy, w, h, r=0.0):
    return rrect(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, r)

def dedupe(poly):
    """Drop points that repeat. Where one arc ends exactly where the next begins the ring carries a doubled
    point, and the triangulator then produces a mesh with a hole in it, which the boolean engine refuses."""
    def ring(cs):
        out = [cs[0]]
        for pt in cs[1:]:
            if abs(pt[0] - out[-1][0]) > 1e-9 or abs(pt[1] - out[-1][1]) > 1e-9: out.append(pt)
        while len(out) > 3 and abs(out[-1][0] - out[0][0]) < 1e-9 and abs(out[-1][1] - out[0][1]) < 1e-9:
            out.pop()                      # shapely closes the ring itself; a repeated last point makes a sliver
        return out
    return Polygon(ring(list(poly.exterior.coords)),
                   [ring(list(r.coords)) for r in poly.interiors]).buffer(0)

def solid(poly, z0, z1):
    """Extrude a polygon, or a group of them, between two heights. Always returns a list of closed solids:
    the boolean engine wants one volume at a time, and several of these shapes come out as groups."""
    parts = list(poly.geoms) if poly.geom_type.startswith('Multi') else [poly]
    out = []
    for q in parts:
        if q.is_empty or q.area <= 0: continue
        q = dedupe(q)
        if q.geom_type.startswith('Multi'):
            for sub in q.geoms: out.extend(solid(sub, z0, z1))
            continue
        m = trimesh.creation.extrude_polygon(q, z1 - z0)
        m.apply_translation([0, 0, z0])
        if not m.is_volume:
            m.merge_vertices(); m.fill_holes(); m.fix_normals()
            if not m.is_volume: raise SystemExit('shell: not a closed solid at %s' % (q.bounds,))
        out.append(m)
    return out

def flat(xs):
    out = []
    for x in xs: out.extend(x) if isinstance(x, list) else out.append(x)
    return out

def diff(a, *bs):   return trimesh.boolean.difference(flat([a, *bs]), engine='manifold')
def union(*ms):     return trimesh.boolean.union(flat(list(ms)), engine='manifold')

# --- the outline: three tight corners and the swept bottom-right one -----------------------------------------
OUTER = rrect(0, 0, d.W, d.H, (d.R_SM, d.R_BIG, d.R_SM, d.R_SM))

# --- the openings in the face ---------------------------------------------------------------------------------
def dpad_hole():
    a, w = d.DPAD_SPAN / 2 + d.DPAD_CLEAR, d.DPAD_WIDTH / 2 + d.DPAD_CLEAR
    cx, cy = d.DPAD_C
    return unary_union([centred(cx, cy, 2 * a, 2 * w, 1.0), centred(cx, cy, 2 * w, 2 * a, 1.0)])

def speaker_holes():
    out, n = [], d.SPK_SLATS
    for i in range(n):
        cx = d.SPK_C[0] + (i - (n - 1) / 2) * d.SPK_PITCH
        s = centred(cx, d.SPK_C[1], d.SPK_SLAT_W, d.SPK_SLAT_L, d.SPK_SLAT_W / 2)
        out.append(affinity.rotate(s, -d.SPK_TILT, origin=(cx, d.SPK_C[1])))
    return unary_union(out)

THROUGH = unary_union([
    centred(*d.SCR_C, *d.SCR_WIN, 2.5),                                   # screen window
    centred(*d.LED_C, *d.LED_WIN, d.LED_WIN[1] / 2),                      # LED light window
    dpad_hole(),
    *[centred(x, y, d.BTN_D + 2 * d.BTN_CLEAR, d.BTN_D + 2 * d.BTN_CLEAR, (d.BTN_D + 2 * d.BTN_CLEAR) / 2)
      for x, y in d.BTN.values()],
    centred(*d.START_C, d.START_SIZE[0] + 2 * d.START_CLEAR, d.START_SIZE[1] + 2 * d.START_CLEAR,
            (d.START_SIZE[1] + 2 * d.START_CLEAR) / 2),
    speaker_holes(),
])

# --- does anything foul anything? -----------------------------------------------------------------------------
# A post went straight through the patch the logo is printed on, and nothing caught it. The logo is not a cut,
# so it never appeared in the list of openings; it is checked here by name.
LOGO_PATCH = centred(d.LOGO_C[0], d.LOGO_C[1], d.LOGO_W, d.LOGO_W * 66.0 / 168.0)

def check():
    named = [
        ('screen window', centred(*d.SCR_C, *d.BEZEL, 2.5)),
        ('LED window',    centred(*d.LED_C, *d.LED_WIN, d.LED_WIN[1] / 2)),
        ('d-pad',         dpad_hole()),
        ('START',         centred(*d.START_C, *d.START_SIZE, d.START_SIZE[1] / 2)),
        ('speaker',       speaker_holes()),
        ('logo patch',    LOGO_PATCH),
    ]
    for k in d.BTN:
        (x, y) = d.BTN[k]
        named.append(('button ' + k, centred(x, y, 2 * d.PILL_R, 2 * d.PILL_R, d.PILL_R)))
    bad = []
    for px, py in d.POSTS:
        post = Polygon(arc(px, py, d.POST_R + d.POST_CLEAR, 0, 2 * math.pi, SEG))
        if not OUTER.buffer(-WALL).contains(post):
            bad.append('post (%g, %g) is not clear of the side wall' % (px, py))
        for nm, geom in named:
            if post.intersects(geom):
                bad.append('post (%g, %g) fouls the %s' % (px, py, nm))
    for i, (ax, ay) in enumerate(d.POSTS):
        for bx, by in d.POSTS[i + 1:]:
            if math.hypot(ax - bx, ay - by) < 2 * (d.POST_R + d.POST_CLEAR):
                bad.append('posts (%g, %g) and (%g, %g) run into each other' % (ax, ay, bx, by))
    if LOGO_PATCH.intersects(THROUGH):
        bad.append('the logo patch has an opening in it; it is printed on, so it must stay flat')
    # Do any two openings run into each other? The speaker grille once merged into a single hole because its
    # slats were cut wider than their own pitch, and nothing noticed: the checks above compare named features
    # with each other, never a feature's own parts. Counting the separate holes catches it.
    want = 3 + len(d.BTN) + 1 + d.SPK_SLATS            # screen, LED window, d-pad, buttons, START, slats
    got = len(THROUGH.geoms) if THROUGH.geom_type.startswith('Multi') else 1
    if got != want:
        bad.append('the face should have %d separate openings but has %d: some of them have merged' % (want, got))
    gap = d.SPK_PITCH * math.cos(math.radians(d.SPK_TILT)) - d.SPK_SLAT_W
    if gap < 0.8:
        bad.append('only %.2f mm of material between speaker slats; it will print as one hole' % gap)
    if bad:
        raise SystemExit('shell layout: ' + '; '.join(bad))
    print('layout clear: %d posts, %d features, %d separate openings, %.2f mm between speaker slats'
          % (len(d.POSTS), len(named), got, gap))

check()

# --- the front shell -------------------------------------------------------------------------------------------
# Built with the outer face at the TOP (z = DEPTH) and the shell going down from it. That matters: with the
# face at z = 0 the only way to look at it is from behind, and the part reads as a mirror image of the console
# -- d-pad on the right, buttons on the left. Built this way up, the view straight down is the face you hold.
# To print it, turn it over in the slicer: 180 degrees about X, face to the bed, no supports.
def z(d0, d1):
    """A layer given as depths below the outer face, returned as absolute z."""
    return (d.DEPTH - d1, d.DEPTH - d0)

def front():
    cavity = OUTER.buffer(-WALL, join_style=1)
    body = union(solid(OUTER, *z(0, d.THICK)),                       # the face
                 solid(OUTER.difference(cavity), *z(0, d.DEPTH)))    # the side walls behind it

    cuts = [solid(THROUGH, *z(-1, d.THICK + 1))]
    # the glass sits in a shallow recess so it finishes flush with the face
    cuts.append(solid(centred(*d.SCR_C, *d.BEZEL, 2.5), *z(-1, d.BEZEL_DEPTH)))
    # each pair of buttons sits in a sunken pill, as on the drawing
    for a, b in (('X', 'Y'), ('A', 'B')):
        (x0, y0), (x1, y1) = d.BTN[a], d.BTN[b]
        cuts.append(solid(LineString([(x0, y0), (x1, y1)]).buffer(d.PILL_R, resolution=16), *z(-1, d.PILL_DEPTH)))
    # USB-C on the right edge, and the top edge: BOOT, RST, BAT_PWR, then the microSD slot
    cuts.append(solid(box(d.W - WALL - 1, d.USB_C - d.USB_SIZE[0] / 2,
                          d.W + 1,        d.USB_C + d.USB_SIZE[0] / 2), *z(d.THICK + 1.0, d.THICK + 1.0 + d.USB_SIZE[1])))
    for x, w in d.EDGE_BTNS:
        cuts.append(solid(box(x - w / 2, d.H - WALL - 1, x + w / 2, d.H + 1), *z(d.THICK + 1.5, d.THICK + 4.5)))
    cuts.append(solid(box(d.SD_SLOT[0], d.H - WALL - 1, d.SD_SLOT[1], d.H + 1), *z(d.THICK + 1.0, d.THICK + 3.0)))
    body = diff(body, *cuts)

    posts = []
    for px, py in d.POSTS:
        c = Polygon(arc(px, py, d.POST_R, 0, 2 * math.pi, SEG))
        h = Polygon(arc(px, py, d.POST_HOLE_R, 0, 2 * math.pi, SEG))
        posts.append(diff(solid(c, *z(d.THICK, d.DEPTH)), solid(h, *z(d.THICK, d.DEPTH + 1))))
    return union(body, *posts)

# --- the back tray ----------------------------------------------------------------------------------------------
def back():
    cavity = OUTER.buffer(-WALL, join_style=1)
    body = union(solid(OUTER, 0, d.THICK), solid(OUTER.difference(cavity), 0, BACK_DEPTH))
    cuts = []
    for px, py in d.POSTS:
        cuts.append(solid(Polygon(arc(px, py, 1.7, 0, 2 * math.pi, SEG)), -1, d.THICK + 1))       # screw shank
        cuts.append(solid(Polygon(arc(px, py, 3.2, 0, 2 * math.pi, SEG)), -1, 1.2))               # countersink
    cuts.append(solid(box(d.W - WALL - 1, d.USB_C - d.USB_SIZE[0] / 2,
                          d.W + 1,        d.USB_C + d.USB_SIZE[0] / 2), d.THICK, BACK_DEPTH + 1))
    cuts.append(solid(box(d.SD_SLOT[0], d.H - WALL - 1, d.SD_SLOT[1], d.H + 1), d.THICK, BACK_DEPTH + 1))
    return diff(body, *cuts)

os.makedirs(os.path.join(ROOT, 'hardware'), exist_ok=True)
for name, mesh in (('front', front()), ('back', back())):
    path = os.path.join(ROOT, 'hardware', 'moonboy-shell-%s.stl' % name)
    mesh.export(path)
    ext = mesh.bounds[1] - mesh.bounds[0]
    print('%-5s %-38s %6.1f x %5.1f x %5.1f mm  %6d triangles  watertight=%s'
          % (name, os.path.relpath(path, ROOT), ext[0], ext[1], ext[2], len(mesh.faces), mesh.is_watertight))
