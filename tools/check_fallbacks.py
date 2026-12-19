#!/usr/bin/env python3
"""Task #79 Phase B regression: no swept site may get a non-zero `or N` fallback back.

The engine reads author data with expressions like `field or N`. Phase A found 99
non-zero fallback sites: 60 SAFE sites (now clamped / given safe defaults), 35 KEEP
sites (zero is a real author choice and is honoured), and 4 FOOTGUN sites (documented
in docs/TASK79_FALLBACK_INVENTORY.md and in the editor's field help).

`D.game.fps` is the one KEEP site whose engine line stays `or 1` on purpose: missing
means 60, and an explicit 0 is written by the exporter (see export.c keepzero) and read
as 30. The platformer keep-zero fields are gravity_on, jump, coyote and var_jump; the
exporter writes 0 only when the key was present in the project, and the engine reads nil
as the playable default. If anyone puts a non-zero fallback back on a swept site, drops
a KEEP site, or drops a keep-zero pass-through, this check fails.
"""
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = ROOT / "moonstudio" / "engine2.lua"
EXPORT = ROOT / "moonstudio" / "export.c"

# The 33 KEEP sites that stay, the 4 FOOTGUN sites that stay documented, and the fps
# engine read (fixed in the exporter). 38 occurrences in all.
ALLOWED = collections.Counter({
    # KEEP: zero is meaningful author data, no code change
    ("m.speed", "1.5"): 1,
    ("sr.cure_chance", "100"): 1,
    ("r.speed", "2"): 1,
    ("r.range", "6"): 1,
    ("r.damage", "1"): 2,
    ("D.game.iframes", "45"): 1,
    ("e.damage", "1"): 1,
    ("w.reload", "40"): 1,
    ("w.rate", "18"): 2,
    ("w.rate", "40"): 1,
    ("w.range", "1.0"): 1,
    ("w.range", "1.2"): 1,
    ("w.damage", "1"): 1,
    ("e.speed", "0.4"): 1,
    ("w.rng", "4"): 1,
    ("e.lose", "180"): 1,
    ("e.chase_speed", "0.8"): 1,
    ("e.reach", "1"): 3,
    ("proj_rec(e.proj).range", "6"): 1,
    ("e.cooldown", "60"): 1,
    ("D.game.text_speed", "1"): 1,
    ("a.frames", "60"): 2,
    ("a.shake", "4"): 1,
    ("a.frames", "20"): 1,
    ("D.game.day_len", "10"): 1,
    ("m.fuel_burn", "1"): 1,
    ("m.rest_rate", "1"): 1,
    ("m.run_over_damage", "1"): 1,
    # FOOTGUN: kept, documented in the inventory and the editor's field help
    ("g.weight_max", "999"): 1,
    ("w.noise", "2"): 1,
    ("r.time_limit", "60"): 2,
    # KEEP engine side of fps: missing = 60, explicit 0 = 30 (export.c writes fps=0)
    ("D.game.fps", "1"): 1,
})

FIELD_OR = re.compile(
    r"([A-Za-z_]\w*(?:\([^)]*\))?(?:\.[A-Za-z_]\w*)+)\s*(?:\)\s*)?or\s+(-?\d+(?:\.\d+)?)"
)


def main():
    found = collections.Counter()
    for line in ENGINE.read_text(encoding="utf-8").splitlines():
        code = line.split("--", 1)[0]
        for m in FIELD_OR.finditer(code):
            if float(m.group(2)) != 0.0:
                found[(m.group(1), m.group(2))] += 1

    bad = 0
    extra = found - ALLOWED
    for (field, num), n in sorted(extra.items()):
        print(f"FAIL: non-zero fallback returned at swept/site {field} or {num} (x{n})")
        bad = 1
    missing = ALLOWED - found
    for (field, num), n in sorted(missing.items()):
        print(f"FAIL: expected KEEP/FOOTGUN site {field} or {num} is gone (x{n})")
        bad = 1

    export = EXPORT.read_text(encoding="utf-8")
    for kind, key in (("gameplay", "fps"), ("faction", "start"),
                      ("gameplay", "gravity_on"), ("gameplay", "coyote"),
                      ("gameplay", "var_jump"), ("gameplay", "jump"),
                      ("gameplay", "btn_jump"), ("gameplay", "btn_run"),
                      ("gameplay", "btn_action"), ("gameplay", "btn_use"),
                      ("gameplay", "btn_slots")):
        if (f'!strcmp(sc->kind, "{kind}") && !strcmp(fl->key, "{key}")') not in export:
            print(f"FAIL: exporter no longer writes explicit zero for {kind}.{key}")
            bad = 1

    if bad:
        return 1
    print(f"ok   {sum(found.values())} KEEP/FOOTGUN fallback sites remain; 60 SAFE sites stay fixed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
