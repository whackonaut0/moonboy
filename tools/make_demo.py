#!/usr/bin/env python3
"""Build the Moon of the Dead demo slice: placeholder art, a project and a world, ready to export.

    python3 tools/make_demo.py demo

Art is drawn in the console's five guide greys, so it imports clean. It is placeholder art - the point
of the slice is the feel: walls that stop you, a zombie that hunts you, a bandage that heals, a trader
who charges you for it, and one quest that pays out.
"""
import os, sys
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else "demo"
ART = os.path.join(OUT, "art")
os.makedirs(ART, exist_ok=True)

# 0 is see-through; 1..5 are the guide greys the console reads as shades.
GREY = {0: None, 1: 0x00, 2: 0x40, 3: 0x80, 4: 0xBF, 5: 0xFF}

def sheet(cells, cell, cols=None):
    """cells: list of row-lists of digit strings. Returns a PIL image."""
    cols = cols or len(cells)
    rows = (len(cells) + cols - 1) // cols
    im = Image.new("RGBA", (cols * cell, rows * cell), (0, 0, 0, 0))
    px = im.load()
    for i, art in enumerate(cells):
        ox, oy = (i % cols) * cell, (i // cols) * cell
        for y, line in enumerate(art):
            for x, ch in enumerate(line):
                v = GREY[int(ch)]
                if v is None:
                    continue
                px[ox + x, oy + y] = (v, v, v, 255)
    return im

def pat(f, n=16):
    """Build an n x n cell from a function of (x, y) returning a shade digit."""
    return ["".join(str(f(x, y)) for x in range(n)) for y in range(n)]

# ---------------------------------------------------------------- tiles, 16 x 16
def grass(x, y):   return 3 if (x * 5 + y * 3) % 7 == 0 else 2
def road(x, y):    return 2 if (x + y) % 13 == 0 else 3
def wall(x, y):
    if y % 8 in (0,):               return 2            # mortar course
    if (x + (8 if (y // 8) % 2 else 0)) % 8 == 0: return 2
    return 4
def water(x, y):   return 3 if (y + (x // 3)) % 4 == 0 else 2
def fence(x, y):
    if x % 8 == 0 or y in (3, 11):  return 1
    return 2
def rubble(x, y):
    v = (x * 7 + y * 11) % 16
    return 1 if v == 0 else (4 if v == 5 else 2)
def door(x, y):
    if x in (0, 15) or y in (0, 15): return 2
    if 6 <= x <= 9 and y == 8:       return 5            # handle
    return 3
def grave(x, y):
    if 5 <= x <= 10 and 3 <= y <= 15: return 4
    if 3 <= x <= 12 and y in (3, 4):  return 4
    return grass(x, y)

TILES = [pat(f) for f in (grass, road, wall, water, fence, rubble, door, grave)]
sheet(TILES, 16, cols=8).save(os.path.join(ART, "tiles.png"))

# ---------------------------------------------------------------- a walking figure, 16 x 16
def figure(face, frame, body, head, outline=1):
    """face: 0 up, 1 right, 2 down, 3 left. frame: 0..3, legs swing on 1 and 3."""
    g = [[0] * 16 for _ in range(16)]
    def box(x0, y0, x1, y1, v):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if 0 <= x < 16 and 0 <= y < 16:
                    g[y][x] = v
    box(5, 1, 10, 6, head)                    # head
    box(5, 1, 10, 1, outline)
    box(4, 7, 11, 11, body)                   # torso
    swing = (1 if frame == 1 else (-1 if frame == 3 else 0))
    box(4 + swing, 12, 6 + swing, 15, body)   # legs
    box(9 - swing, 12, 11 - swing, 15, body)
    if face == 1:   box(10, 7, 11, 10, outline)        # the arm that is nearer
    elif face == 3: box(4, 7, 5, 10, outline)
    if face == 2:                                      # a face, when you can see it
        g[4][7] = outline; g[4][8] = outline
        box(6, 5, 9, 5, outline)
    elif face == 0:
        box(5, 2, 10, 5, body)                         # the back of a head
    return ["".join(str(v) for v in row) for row in g]

HERO = [figure(f, k, body=4, head=5, outline=1) for f in range(4) for k in range(4)]
sheet(HERO, 16, cols=16).save(os.path.join(ART, "hero.png"))

# a shambler: darker, arms out, and four frames of falling over
ZOM = [figure(f, k, body=1, head=2, outline=4) for f in range(4) for k in range(4)]
def falling(k):
    g = [[0] * 16 for _ in range(16)]
    h = 15 - k * 3
    for y in range(h, 16):
        for x in range(2 + k, 14 - k):
            g[y][x] = 2 if (x + y) % 3 else 1
    return ["".join(str(v) for v in row) for row in g]
ZOM += [falling(k) for k in range(4)]
ZOM += [falling(3)]                                     # the corpse that stays
sheet(ZOM, 16, cols=16).save(os.path.join(ART, "zombie.png"))

# ---------------------------------------------------------------- UI and items, 8 x 8
F = {
    "tl": ["44444444", "43333333", "43222222", "43222222", "43222222", "43222222", "43222222", "43222222"],
    "t":  ["44444444", "33333333", "22222222", "22222222", "22222222", "22222222", "22222222", "22222222"],
    "tr": ["44444444", "33333334", "22222234", "22222234", "22222234", "22222234", "22222234", "22222234"],
    "l":  ["43222222"] * 8,
    "c":  ["22222222"] * 8,
    "r":  ["22222234"] * 8,
    "bl": ["43222222", "43222222", "43222222", "43222222", "43222222", "43222222", "43333333", "44444444"],
    "b":  ["22222222", "22222222", "22222222", "22222222", "22222222", "22222222", "33333333", "44444444"],
    "br": ["22222234", "22222234", "22222234", "22222234", "22222234", "22222234", "33333334", "44444444"],
}
BANDAGE = ["00000000", "05555550", "05111150", "05151150", "05155150", "05111150", "05555550", "00000000"]
CAP     = ["00000000", "00444000", "04555400", "45545540", "45555540", "04555400", "00444000", "00000000"]
PILLS   = ["00000000", "00055000", "00511500", "05155150", "05115150", "00511500", "00055000", "00000000"]
UI = [F["tl"], F["t"], F["tr"], F["l"], F["c"], F["r"], F["bl"], F["b"], F["br"],
      BANDAGE, CAP, PILLS]
sheet(UI, 8, cols=3).save(os.path.join(ART, "ui.png"))

# ---------------------------------------------------------------- sprite ids
def spr(sheet_no, cell): return (sheet_no << 12) | cell
S_TILES, S_HERO, S_ZOM, S_UI = 0, 1, 2, 3
HERO0   = spr(S_HERO, 0)
ZOM0    = spr(S_ZOM, 0)
ZOM_DIE = spr(S_ZOM, 16)
ZOM_BODY= spr(S_ZOM, 20)
FRAME0  = spr(S_UI, 0)
I_BANDAGE, I_CAP, I_PILLS = spr(S_UI, 9), spr(S_UI, 10), spr(S_UI, 11)

# ---------------------------------------------------------------- the project
def rec(kind, n, fields):
    out = ["[%s %d]" % (kind, n)]
    for k, v in fields.items():
        out.append("%s = %s" % (k, v))
    return "\n".join(out) + "\n"

P = ["# Moonboy project. Written by Moonside Editor. Safe to read and to keep in version control.",
     "# Opening this in a different Moonside Editor is fine: unknown lines are skipped, missing ones default.",
     "format = 1", ""]

P.append(rec("gameplay", 0, {
    "title": "Moon of the Dead", "player_spr": HERO0, "player_size": 1, "player_pal": 6,
    "start_x": 3, "start_y": 15, "ui_pal": 6, "music_on": 0,
    "genre": 0, "view": 0, "move_style": 0, "diagonals": 1,
    "walk": "0.9000", "run": "1.5000", "accel": "4.0000", "friction": "5.0000",
    "camera": 1, "deadzone": 24, "shake": 1,
    "hearts": 1, "max_hp": 6, "iframes": 40, "knockback": 1, "respawn": 0, "permadeath": 0,
    "slots": 8, "hotbar": 3, "weight_on": 1, "weight_max": 30, "drop_on_death": 0,
    "money_item": 1, "xp_on": 1, "max_level": 10,
    "fps": 1, "start_map": 0, "text_speed": 1, "transition": 1, "screen": 1,
    "frame_spr": FRAME0, "frame_pal": 6,
    "notes": "A slice, to find out how it feels. The art is placeholder.",
}))

# health is the player's own, not a meter; stamina is a meter so the HUD has one to show
P.append(rec("meter", 0, {"name": "Stamina", "start": 100, "maximum": 100, "drain_per_min": 0,
                          "drain_running": 40, "regen_per_min": 30, "empty_does": 0,
                          "hud": 1, "hud_slot": 0, "pal": 6, "colour_shade": 4}))
P.append(rec("var", 0, {"name": "Met Mara"}))

P.append(rec("enemy", 0, {
    "name": "Shambler", "sprite": ZOM0, "scale": 1, "pal": 6,
    "hp": 8, "armour": 0, "damage": 2, "reach": "1.0000", "cooldown": 45,
    "speed": "0.2500", "chase_speed": "0.6000", "spot": 1, "sight": 7, "lose": 150,
    "spr_move": ZOM0, "n_move": 4, "spd_move": 10,
    "spr_death": ZOM_DIE, "n_death": 4, "spd_death": 8,
    "spr_corpse": ZOM_BODY, "corpse_mode": 1, "corpse_secs": 4,
    "xp": 5, "drop": 0, "drop_pct": 45,
}))

P.append(rec("npc", 0, {
    "name": "Mara", "sprite": HERO0, "scale": 1, "pal": 6, "mood": 3, "role": 1,
    "spr_idle": HERO0 + 8, "n_idle": 1, "spr_talk": HERO0 + 8, "n_talk": 1,
    "sells1": 0, "sells2": 2, "buys_kind": 0, "markup": 150, "restock": 0,
    "hp": 10, "essential": 1,
}))

P.append(rec("weapon", 0, {"name": "Bat", "kind": 0, "damage": 4, "range": "1.3000",
                           "rate": 20, "knockback": 2, "ammo": 0}))

P.append(rec("item", 0, {"name": "Bandage", "kind": 2, "sprite": I_BANDAGE, "pal": 6,
                         "stack": 5, "weight": "1.0000", "value": 6,
                         "use": 1, "amount": 3, "consumed": 1}))
P.append(rec("item", 1, {"name": "Cap", "kind": 0, "sprite": I_CAP, "pal": 6,
                         "stack": 99, "weight": "0.0000", "value": 1, "use": 0}))
P.append(rec("item", 2, {"name": "Pills", "kind": 2, "sprite": I_PILLS, "pal": 6,
                         "stack": 3, "weight": "1.0000", "value": 12,
                         "use": 2, "amount": 1, "consumed": 1}))

P.append(rec("status", 0, {"name": "Infected", "icon": I_PILLS, "pal": 6,
                           "seconds": 30, "stacks": 0, "dps": 0, "hps": 0,
                           "speed_pct": 80, "flashes": 1,
                           "cured_by": 2, "cure_chance": 100,
                           "on_end": 2, "becomes": 0}))

P.append(rec("quest", 0, {"name": "Clear the yard", "kind": 1, "brief": "Mara wants the yard clear.",
                          "target_enemy": 0, "count": 3,
                          "reward_item": 1, "reward_count": 8, "reward_xp": 10}))

P.append(rec("talk", 0, {
    "name": "Mara, first meeting",
    "who1": 0, "line1": "Stop there. You are not one of them, are you.",
    "who2": 0, "line2": "Three of them got into the yard behind me. I have a bat and no arms left to swing it.",
    "who3": 0, "line3": "Clear them out and I will see you right. Press A to swing, X to use what you are holding.",
}))
P.append(rec("talk", 1, {
    "name": "Mara, after",
    "who1": 0, "line1": "That is the yard clear, then. Take the caps, you earned them.",
}))

# actions: the meeting, the quest, her shop, the payoff
P.append(rec("action", 0, {"name": "Mara talks", "what": 27, "talk": 0}))
P.append(rec("action", 1, {"name": "Start the yard", "what": 22, "quest": 0}))
P.append(rec("action", 2, {"name": "Remember her", "what": 7, "var": 0, "var_val": 1}))
P.append(rec("action", 3, {"name": "Open her shop", "what": 24, "who": 0}))
P.append(rec("action", 4, {"name": "Mara pays up", "what": 27, "talk": 1}))
P.append(rec("action", 5, {"name": "Finish the yard", "what": 23, "quest": 0}))

# triggers
P.append(rec("trigger", 0, {"name": "Meet Mara", "when": 0, "repeat": 0, "delay": 0,
                            "map": 0, "x": 3, "y": 17, "w": 4, "h": 3, "show_on_map": 1,
                            "by_who": 0, "needs_item": -1, "needs_var": -1,
                            "act1": 0, "act2": 1, "act3": 2,
                            "act4": -1, "act5": -1, "act6": -1, "act7": -1, "act8": -1}))
P.append(rec("trigger", 1, {"name": "Her shop", "when": 1, "repeat": 2, "delay": 0,
                            "map": 0, "x": 6, "y": 17, "w": 2, "h": 3, "show_on_map": 1,
                            "by_who": 0, "needs_item": -1, "needs_var": 0,
                            "needs_var_op": 4, "needs_var_val": 1,
                            "act1": 3, "act2": -1, "act3": -1, "act4": -1,
                            "act5": -1, "act6": -1, "act7": -1, "act8": -1}))

# Which art the project uses, so opening it in Moonside Editor brings the sheets back without importing them
# by hand. Paths are relative to the project, and a copy sits in the -art folder beside it as the
# fallback Moonside Editor itself writes when you save.
import shutil
COPY = os.path.join(OUT, "moon-of-the-dead-art")
os.makedirs(COPY, exist_ok=True)
art = ["", "[art]", "tileset = 0"]
for i, (name, cell) in enumerate((("tiles", 16), ("hero", 16), ("zombie", 16), ("ui", 8))):
    shutil.copyfile(os.path.join(ART, name + ".png"), os.path.join(COPY, "%d.png" % i))
    art.append("sheet %d = %d 6 art/%s.png" % (i, cell, name))
    art.append("copy %d = moon-of-the-dead-art/%d.png" % (i, i))
P.append("\n".join(art) + "\n")

open(os.path.join(OUT, "moon-of-the-dead.moon"), "w", newline="\n").write("\n".join(P))

# ---------------------------------------------------------------- the world
W, H = 30, 24
GRASS, ROAD, WALL, WATER, FENCE, RUBBLE, DOOR, GRAVE = range(8)
ground = [[GRASS] * W for _ in range(H)]

def fill(x0, y0, x1, y1, t):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if 0 <= x < W and 0 <= y < H:
                ground[y][x] = t

fill(0, 0, W - 1, 0, WALL); fill(0, H - 1, W - 1, H - 1, WALL)       # the edge of the world
fill(0, 0, 0, H - 1, WALL); fill(W - 1, 0, W - 1, H - 1, WALL)
fill(1, 14, W - 2, 16, ROAD)                                          # the street
fill(3, 6, 12, 12, WALL)                                              # a building
fill(7, 12, 8, 12, DOOR)
fill(17, 4, 26, 10, WALL)                                             # another one
fill(21, 10, 22, 10, DOOR)
fill(14, 19, 24, 22, WATER)                                           # the pond
fill(2, 18, 2, 22, FENCE); fill(2, 22, 11, 22, FENCE)                 # the yard, fenced
fill(11, 18, 11, 22, FENCE)
fill(4, 20, 6, 20, RUBBLE)
fill(26, 18, 27, 19, GRAVE)

rows = []
rows.append("# Moonboy world. Tiles are one number per cell, row by row.")
rows.append("[tileset]")
rows.append("sheet = 0")
rows.append("")
# what each tile does: solid walls and fences, water you wade in, rubble that slows you
for t, kind, val in ((WALL, 1, 0), (WATER, 2, 0), (FENCE, 1, 0), (RUBBLE, 6, 0), (GRAVE, 1, 0)):
    rows.append("flag %d = %d %d" % (t, kind, val))
rows.append("")
rows.append("[map 0]")
rows.append("name = Fairview Road")
rows.append("size = %d %d" % (W, H))
for layer in range(5):
    rows.append("layer %d" % layer)
    for y in range(H):
        if layer == 0:
            rows.append(",".join("%d:6" % (ground[y][x] + 1) for x in range(W)))
        else:
            rows.append(",".join("0:0" for _ in range(W)))
# three shamblers in the fenced yard, and Mara on the road beside it
for a in (("0 0 5 19 2 1 6 6 yard1"),
          ("0 0 8 20 2 1 6 6 yard2"),
          ("0 0 6 21 2 4 7 6 yard3"),
          ("1 0 5 17 2 0 0 6 mara")):
    rows.append("actor " + a)
rows.append("")
open(os.path.join(OUT, "moon-of-the-dead.moon.world"), "w", newline="\n").write("\n".join(rows))

print("wrote %s/moon-of-the-dead.moon and its world, plus %s" % (OUT, ART))
