#!/usr/bin/env python3
"""Platformer Phase 1 proofs: minimal carts and exporter keep-zero tests.

Every case builds a temporary cart with only the fields under test, runs the headless
emulator and checks the probe. The exporter tests export a small project with each
keep-zero field present as 0 and then absent, check data.lua for both sides, and run
the exported data.lua under the same behavior probes.
"""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = ROOT / "moonstudio" / "engine2.lua"
EMPTY_TABLES = (
    "enemies={}, npcs={}, mounts={}, weapons={}, projectiles={}, items={},\n"
    " effects={}, statuses={}, quests={}, recipes={}, crops={}, factions={},\n"
    " vars={}, actions={}, talks={}, meters={}, triggers={},\n"
    " frame={}, frame_pal=0,\n"
)


def lua_string(data: bytes) -> str:
    return '"' + "".join("\\%03d" % b for b in data) + '"'


def span(u0: int, u1: int, buttons: str) -> str:
    """Input span in emulator frame indices (f = update - 1)."""
    return f"{u0 - 1}-{u1 - 1}:{buttons}"


def spans(*items: str) -> str:
    return ";".join(items)


def make_map(path: Path, w: int, h: int, solid=(), kv=None, kinds=None, who=None):
    kf = bytearray(w * h)
    for x, y in solid:
        if 0 <= x < w and 0 <= y < h:
            kf[y * w + x] = 1
    if kinds:
        for (x, y), v in kinds.items():
            if 0 <= x < w and 0 <= y < h:
                kf[y * w + x] = v
    kv_s = ""
    if kv:
        kv_s = "{" + ",".join(f"[{y * w + x}]={v}" for (x, y), v in kv.items()) + "}"
    who_s = "{" + ",".join(who or ()) + "}"
    g = bytes(w * h * 2)
    gp = bytes(w * h)
    (path / "map0.lua").write_text(
        "return {\n w=%d, h=%d,\n g=%s, gp=%s, kf=%s,\n"
        " kv=%s, detail=\"\", over={\"\", \"\"}, who=%s,\n}\n"
        % (w, h, lua_string(g), lua_string(gp), lua_string(bytes(kf)), kv_s or "{}", who_s),
        encoding="utf-8",
    )


def make_cart(tmp: Path, name: str, game: dict, w: int, h: int, solid=(),
              kv=None, probe: str = "", frames: int = 60, data_text: str | None = None,
              map_written: bool = True, kinds=None, psize: int = 8, who=None) -> Path:
    d = tmp / name
    d.mkdir(parents=True, exist_ok=True)
    if data_text is None:
        fields = " ".join(f"{k}={v}," for k, v in game.items())
        data_text = (
            "return {\n game = { %s },\n psize=%d, player_pal=0, ui_pal=0,\n"
            " maps = { {w=%d,h=%d,name=\"Test\"} },\n%s}\n"
            % (fields, psize, w, h, EMPTY_TABLES)
        )
    (d / "data.lua").write_text(data_text, encoding="utf-8")
    if map_written:
        make_map(d, w, h, solid, kv, kinds, who)
    engine = ENGINE.read_text(encoding="utf-8")
    (d / "main.lua").write_text(engine + probe, encoding="utf-8")
    return d


def run_emu(emu: Path, cart: Path, frames: int, input_script: str = ""):
    cmd = [str(emu), str(cart), "--headless", "--frames", str(frames)]
    if input_script:
        cmd += ["--input", input_script]
    p = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    out = p.stdout + "\n" + p.stderr
    m = re.search(r"state=(\w+)", out)
    state = m.group(1) if m else "unknown"
    if p.returncode != 0 or state != "running":
        err = ""
        em = re.search(r"error: (.*)", out)
        if em:
            err = em.group(1).strip()
        raise RuntimeError(f"emulator state={state} rc={p.returncode} {err}")
    probes = []
    for ln in out.splitlines():
        ln = ln.strip()
        if ln.startswith("[cart] PROBE "):
            body = ln[len("[cart] PROBE "):]
            kv = {}
            for tok in body.split():
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    kv[k] = v
            probes.append(kv)
    return probes


def probe_wrap(frames: int, checks: str, summary: str, extra: str = "") -> str:
    return f"""
-- Probe appended in the same chunk, so it can see the engine's locals.
local _probe_base_update = _update
local _pf = 0
local _min_y = 1e9
local _max_dy = 0
local _prev_y = nil
local _saw_up = false
local _y0 = 0
local _cam_min, _cam_max = 1e9, -1e9
function _update()
  _probe_base_update()
  _pf = _pf + 1
  if _pf == 1 then _y0 = player.y end
  if cam.y < _cam_min then _cam_min = cam.y end
  if cam.y > _cam_max then _cam_max = cam.y end
  if player.y < _min_y then _min_y = player.y end
  if _prev_y then
    local d = player.y - _prev_y
    if d > _max_dy then _max_dy = d end
  end
  _prev_y = player.y
  if (player.vy or 0) < -0.5 then _saw_up = true end
  {extra}
  if _pf == {frames} then
    local function need(c, m) if not c then error("FAIL: " .. m) end end
    {checks}
    print(string.format("PROBE {summary}"))
  end
end
"""


def fmt_num(v):
    return f"{v:.4f}"


class Suite:
    def __init__(self, emu: Path, moonstudio: Path | None):
        self.emu = emu
        self.moonstudio = moonstudio
        self.passed = 0
        self.failed = 0

    def check(self, name: str, fn):
        try:
            detail = fn()
            self.passed += 1
            print(f"PASS {name} {detail}")
        except Exception as exc:
            self.failed += 1
            print(f"FAIL {name}: {exc}")

    def probe_case(self, tmp: Path, name: str, game: dict, w: int, h: int,
                   solid, checks: str, summary: str, frames: int, input_script: str = "",
                   extra: str = ""):
        probe = probe_wrap(frames, checks, summary, extra)
        cart = make_cart(tmp, name, game, w, h, solid, probe=probe)
        probes = run_emu(self.emu, cart, frames, input_script)
        if not probes:
            raise RuntimeError("no PROBE line")
        return probes[-1]


def run_phase1(s: Suite, tmp: Path):
    # 1. Gravity and safe defaults: no gravity/jump keys, floor at row 6.
    def c_gravity2():
        frames = 60
        checks = (
            'need(math.abs(player.y - 40) < 0.01, "y=" .. player.y .. " expected 40");\n'
            '    need(math.abs(player.vy or 0) < 0.01, "vy=" .. tostring(player.vy));\n'
            '    need(player.on_ground == true, "on_ground=" .. tostring(player.on_ground));'
        )
        probe = probe_wrap(frames, checks,
                           'y=%.4f vy=%.4f og=%s start=%.4f',
                           "")
        probe = probe.replace(
            'print(string.format("PROBE y=%.4f vy=%.4f og=%s start=%.4f"))',
            'print(string.format("PROBE y=%.4f vy=%.4f og=%s start=%.4f", player.y, player.vy or 0, tostring(player.on_ground), _y0))'
        )
        cart = make_cart(tmp, "gravity_default",
                         {"view": 1, "walk": 1, "start_x": 1, "start_y": 1},
                         20, 12, [(x, 6) for x in range(20)], probe=probe)
        run_emu(s.emu, cart, frames)
        return f"frame={frames} floor=40"
    s.check("gravity_default", c_gravity2)

    # 2. Jump height: jump=2, gravity=0.35, var_jump=0, tap A.
    def c_jump_height():
        frames = 80
        checks = (
            'need(math.abs(player.y - 40) < 0.01, "did not land: y=" .. player.y);\n'
            '    local rise = 40 - _min_y;\n'
            '    need(rise > 14 and rise < 18, "rise=" .. rise .. " expected 16 +/- 2");'
        )
        probe = probe_wrap(frames, checks, "rise=%.4f miny=%.4f", "")
        probe = probe.replace(
            'print(string.format("PROBE rise=%.4f miny=%.4f"))',
            'print(string.format("PROBE rise=%.4f miny=%.4f", 40 - _min_y, _min_y))'
        )
        cart = make_cart(tmp, "jump_height",
                         {"view": 1, "walk": 1, "start_x": 1, "start_y": 5,
                          "jump": 2, "gravity": 0.35, "var_jump": 0},
                         20, 12, [(x, 6) for x in range(20)], probe=probe)
        pr = run_emu(s.emu, cart, frames, spans(span(2, 2, "A")))
        return f"rise={pr[-1].get('rise')}"
    s.check("jump_height", c_jump_height)

    # 3. Variable jump: hold vs tap for var_jump=1, equal for var_jump=0.
    def c_var_jump():
        def run(vj, input_script):
            frames = 90
            checks = 'need(math.abs(player.y - 40) < 0.01, "did not land: y=" .. player.y);'
            probe = probe_wrap(frames, checks, "rise=%.4f", "")
            probe = probe.replace(
                'print(string.format("PROBE rise=%.4f"))',
                'print(string.format("PROBE rise=%.4f", 40 - _min_y))'
            )
            cart = make_cart(tmp, f"var_jump_{vj}", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
                "jump": 3, "gravity": 0.35, "var_jump": vj,
            }, 20, 12, [(x, 6) for x in range(20)], probe=probe)
            pr = run_emu(s.emu, cart, frames, input_script)
            return float(pr[-1]["rise"])
        hold = spans(span(2, 40, "A"))
        tap = spans(span(2, 2, "A"))
        h1, t1 = run(1, hold), run(1, tap)
        if not h1 > t1 + 5:
            raise AssertionError(f"var_jump=1 hold {h1} not above tap {t1} + 5")
        h0, t0 = run(0, hold), run(0, tap)
        if abs(h0 - t0) > 1:
            raise AssertionError(f"var_jump=0 hold {h0} != tap {t0}")
        return f"v1 hold={h1:.2f} tap={t1:.2f}; v0 hold={h0:.2f} tap={t0:.2f}"
    s.check("var_jump", c_var_jump)

    # 4. Jumps in a row: jumps=2 takes a second press, jumps=1 ignores it.
    def c_jumps():
        def run(j, input_script):
            frames = 120
            checks = 'need(math.abs(player.y - 40) < 0.01, "did not land: y=" .. player.y);'
            probe = probe_wrap(frames, checks, "rise=%.4f", "")
            probe = probe.replace(
                'print(string.format("PROBE rise=%.4f"))',
                'print(string.format("PROBE rise=%.4f", 40 - _min_y))'
            )
            cart = make_cart(tmp, f"jumps_{j}", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
                "jump": 3, "gravity": 0.35, "var_jump": 0, "jumps": j,
            }, 20, 20, [(x, 6) for x in range(20)], probe=probe)
            pr = run_emu(s.emu, cart, frames, input_script)
            return float(pr[-1]["rise"])
        one = spans(span(2, 2, "A"))
        two = spans(span(2, 2, "A"), span(10, 10, "A"))
        d2, s2 = run(2, two), run(2, one)
        if not d2 > s2 + 5:
            raise AssertionError(f"jumps=2 two {d2} not above one {s2} + 5")
        d1, s1 = run(1, two), run(1, one)
        if abs(d1 - s1) > 1:
            raise AssertionError(f"jumps=1 two {d1} != one {s1}")
        return f"j2 two={d2:.2f} one={s2:.2f}; j1 two={d1:.2f} one={s1:.2f}"
    s.check("jumps", c_jumps)

    # 5. Coyote grace: walk off a ledge, press A 3 frames later vs 8 frames later.
    def c_coyote():
        def run(coy, press_u, label):
            frames = 30
            checks = "need(player.x > 39, 'did not walk off the ledge: x=' .. player.x);"
            probe = probe_wrap(frames, checks, "saw_up=%s x=%.4f y=%.4f", "")
            probe = probe.replace(
                'print(string.format("PROBE saw_up=%s x=%.4f y=%.4f"))',
                'print(string.format("PROBE saw_up=%s x=%.4f y=%.4f", tostring(_saw_up), player.x, player.y))'
            )
            cart = make_cart(tmp, f"coyote_{coy}_{label}", {
                "view": 1, "walk": 1, "start_x": 3, "start_y": 5,
                "jump": 3, "gravity": 0.35, "var_jump": 0, "coyote": coy,
            }, 20, 30, [(x, 6) for x in range(5)], probe=probe)
            walk = span(1, 16, "RIGHT")
            inp = spans(walk, span(press_u, press_u, "A"))
            pr = run_emu(s.emu, cart, frames, inp)
            return pr[-1]["saw_up"] == "true"
        ok6 = run(6, 19, "3f")
        no6 = run(6, 24, "8f")
        no0 = run(0, 19, "3f")
        if not ok6:
            raise AssertionError("coyote=6 did not jump 3 frames after the ledge")
        if no6:
            raise AssertionError("coyote=6 jumped 8 frames after the ledge")
        if no0:
            raise AssertionError("coyote=0 jumped 3 frames after the ledge")
        return "c6@3=true c6@8=false c0@3=false"
    s.check("coyote", c_coyote)

    # 6. fall_max and no tunnelling: 80 px above a one-tile floor, cap 20 and 8.
    def c_fall_max():
        def run(cap):
            frames = 60
            checks = (
                'need(math.abs(player.y - 88) < 0.01, "y=" .. player.y .. " expected 88");\n'
                '    need(_max_dy <= ' + str(cap) + ' + 0.01, "max dy=" .. _max_dy .. " above cap");'
            )
            probe = probe_wrap(frames, checks, "y=%.4f maxdy=%.4f", "")
            probe = probe.replace(
                'print(string.format("PROBE y=%.4f maxdy=%.4f"))',
                'print(string.format("PROBE y=%.4f maxdy=%.4f", player.y, _max_dy))'
            )
            cart = make_cart(tmp, f"fallmax_{cap}", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 1,
                "gravity": 0.35, "fall_max": cap,
            }, 8, 16, [(1, 12)], probe=probe)
            pr = run_emu(s.emu, cart, frames)
            return float(pr[-1]["y"]), float(pr[-1]["maxdy"])
        y20, d20 = run(20)
        y8, d8 = run(8)
        return f"cap20 y={y20} maxdy={d20}; cap8 y={y8} maxdy={d8}"
    s.check("fall_max", c_fall_max)

    # 7. Gravity off: explicit zero is flight; missing gravity_on falls by default.
    def c_gravity_off():
        def flight(input_script):
            frames = 60
            checks = (
                'need(player.on_ground == false, "on_ground=" .. tostring(player.on_ground));\n'
                '    need(math.abs(player.x - 8) < 0.01, "drifted x=" .. player.x);'
            )
            probe = probe_wrap(frames, checks, "y=%.4f vy=%.4f og=%s", "")
            probe = probe.replace(
                'print(string.format("PROBE y=%.4f vy=%.4f og=%s"))',
                'print(string.format("PROBE y=%.4f vy=%.4f og=%s", player.y, player.vy or 0, tostring(player.on_ground)))'
            )
            cart = make_cart(tmp, "gravity_off", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 10,
                "gravity_on": 0,
            }, 20, 30, [], probe=probe)
            pr = run_emu(s.emu, cart, frames, input_script)
            return float(pr[-1]["y"])
        idle = flight("")
        up = flight(spans(span(1, 10, "UP")))
        down = flight(spans(span(1, 10, "DOWN")))
        if abs(idle - 80) > 0.01 or abs(up - 70) > 0.01 or abs(down - 90) > 0.01:
            raise AssertionError(f"flight idle={idle} up={up} down={down}, expected 80/70/90")

        frames = 60
        checks = (
            'need(player.y > 80.5, "did not fall without gravity_on: y=" .. player.y);\n'
            '    need(player.on_ground == true, "never landed on the map boundary");'
        )
        probe = probe_wrap(frames, checks, "y=%.4f og=%s", "")
        probe = probe.replace(
            'print(string.format("PROBE y=%.4f og=%s"))',
            'print(string.format("PROBE y=%.4f og=%s", player.y, tostring(player.on_ground)))'
        )
        cart = make_cart(tmp, "gravity_default_absent", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 10,
        }, 20, 30, [], probe=probe)
        pr = run_emu(s.emu, cart, frames)
        return f"flight idle={idle:.1f} up={up:.1f} down={down:.1f}; absent fell to {pr[-1]['y']}"
    s.check("gravity_off_and_default", c_gravity_off)

    # 8. Walls and ceiling.
    def c_walls_ceiling():
        frames = 40
        checks = (
            'need(math.abs(player.x - 32) < 0.01, "x=" .. player.x .. " expected 32");\n'
            '    need(math.abs(player.y - 56) < 0.01, "y=" .. player.y .. " expected 56");\n'
            '    need(player.on_ground == true, "not on ground");'
        )
        probe = probe_wrap(frames, checks, "x=%.4f y=%.4f", "")
        probe = probe.replace(
            'print(string.format("PROBE x=%.4f y=%.4f"))',
            'print(string.format("PROBE x=%.4f y=%.4f", player.x, player.y))'
        )
        cart = make_cart(tmp, "wall", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 7,
        }, 20, 16, [(x, 8) for x in range(20)] + [(5, y) for y in range(2, 9)], probe=probe)
        pr = run_emu(s.emu, cart, frames, spans(span(1, 40, "RIGHT")))
        wx = pr[-1]["x"]

        frames = 60
        checks = (
            'need(_min_y >= 23.999, "went through the ceiling: min_y=" .. _min_y);\n'
            '    need(_min_y <= 24.5, "never reached the ceiling: min_y=" .. _min_y);\n'
            '    need(player.vy <= 0.01 or player.y > 24, "ceiling left upward speed");\n'
            '    need(math.abs(player.y - 56) < 0.01, "did not land: y=" .. player.y);'
        )
        probe = probe_wrap(frames, checks, "miny=%.4f y=%.4f", "")
        probe = probe.replace(
            'print(string.format("PROBE miny=%.4f y=%.4f"))',
            'print(string.format("PROBE miny=%.4f y=%.4f", _min_y, player.y))'
        )
        cart = make_cart(tmp, "ceiling", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 7,
            "jump": 10, "gravity": 0.35, "var_jump": 0,
        }, 20, 16, [(x, 8) for x in range(20)] + [(x, 2) for x in range(20)], probe=probe)
        pr = run_emu(s.emu, cart, frames, spans(span(2, 2, "A")))
        return f"wall x={wx}; ceiling miny={pr[-1]['miny']}"
    s.check("walls_ceiling", c_walls_ceiling)


# ---- Phase 2: ground behavior, tile kinds, box edges, camera ----

# ---- Ruling 1: shared action block in side-on, authored buttons, player remap menu ----

def lua_tables(**kw) -> str:
    s = EMPTY_TABLES
    for k, v in kw.items():
        s = s.replace(f"{k}={{}},", f"{k}={v},")
    return s


def luadata(game: dict, w: int, h: int, psize: int = 8, **kw) -> str:
    fields = " ".join(f"{k}={v}," for k, v in game.items())
    return (
        "return {\n game = { %s },\n psize=%d, player_pal=0, ui_pal=0,\n"
        " maps = { {w=%d,h=%d,name=\"Test\"} },\n%s}\n"
        % (fields, psize, w, h, lua_tables(**kw))
    )


def run_ruling1(s: Suite, tmp: Path):
    side = {"view": 1, "walk": 1, "run": 2, "start_x": 1, "start_y": 5}
    floor = [(x, 6) for x in range(20)]

    def mk(name, game, probe, who=None, kinds=None, psize=8, **tables_kw):
        return make_cart(tmp, name, game, 20, 10, floor, kinds=kinds, who=who,
                         probe=probe, data_text=luadata(game, 20, 10, psize, **tables_kw))

    # 1. Talk to an NPC in a side-on cart with the default side-on action button (Up).
    def c_talk():
        frames = 25
        checks = (
            'need(say ~= nil, "no talk box opened");\n'
            '    need(say.lines and #say.lines > 0, "talk box has no lines");'
        )
        cart = mk("r1_talk", dict(side), probe_wrap(frames, checks, "ok"),
                  who=['{k=1,id=0,x=2,y=5,face=3,act=0}'],
                  npcs='{ { name="Elder", mood=0, greeting="Hello", role=0, hp=10, damage=0 } }')
        run_emu(s.emu, cart, frames, spans(span(1, 2, "RIGHT"), span(5, 5, "UP")))
        return "Up opened the NPC conversation"
    s.check("r1_side_talk", c_talk)

    # 2. Attack an enemy in side-on (weapon + actor in reach).
    def c_attack():
        frames = 12
        checks = 'need(actors[1] and actors[1].hp < 10, "enemy not hit: hp=" .. tostring(actors[1] and actors[1].hp));'
        cart = mk("r1_attack", dict(side), probe_wrap(frames, checks, "ok"),
                  who=['{k=0,id=0,x=2,y=5,face=3,act=0}'],
                  weapons='{ { name="Stick", kind=0, damage=5, range=1.2, rate=18 } }',
                  enemies='{ { name="Blob", hp=10, damage=0, spot=0, armour=0 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "UP")))
        return "Up hit the enemy for 5"
    s.check("r1_side_attack", c_attack)

    # 3. Mount get on and off with the action button.
    def c_mount():
        frames = 14
        checks = (
            'need(_rode == true, "never got on the mount");\n'
            '    need(U.riding == nil, "still riding after the second press");'
        )
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 6 then _rode = (U.riding ~= nil) end")
        cart = mk("r1_mount", dict(side), probe,
                  who=['{k=2,id=0,x=2,y=5,face=0,act=0}'],
                  mounts='{ { name="Bike", kind=1, speed=2 } }')
        run_emu(s.emu, cart, frames, spans(span(3, 3, "UP"), span(9, 9, "UP")))
        return "Up mounted and dismounted"
    s.check("r1_side_mount", c_mount)

    # 4. X uses an item in side-on.
    def c_use():
        frames = 12
        checks = (
            'need(math.abs(player.hp - 13) < 0.01, "hp=" .. player.hp);\n'
            '    need(inv_count(0) == 0, "item was not used up");'
        )
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 1 then player.hp = 10; inv_add(0, 1); player.slot = 1 end")
        cart = mk("r1_use", dict(side, max_hp=100, slots=8), probe,
                  items='{ { name="Herb", kind=1, use=1, amount=3, consumed=1, stack=5 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "X")))
        return "X healed 10 -> 13 and consumed the herb"
    s.check("r1_side_use", c_use)

    # 5. X plants a seed in side-on.
    def c_plant():
        frames = 12
        checks = (
            'need(plant_at_player() ~= nil, "seed was not planted");\n'
            '    need(inv_count(0) == 0, "seed was not taken from the pocket");'
        )
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 1 then inv_add(0, 1); player.slot = 1 end")
        cart = mk("r1_plant", dict(side, slots=8), probe,
                  crops='{ { name="Turnip", seed=0, stages=2 } }',
                  items='{ { name="Seeds", kind=7, stack=5 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "X")))
        return "X planted the seed"
    s.check("r1_side_plant", c_plant)

    # 6. X opens crafting while standing on a Door tile.
    def c_craft():
        frames = 10
        checks = (
            'need(U.craft_open == true, "crafting did not open");\n'
            '    need(#craft_list() > 0, "recipe list is empty");'
        )
        game = dict(side); game["start_x"] = 2
        cart = mk("r1_craft", game, probe_wrap(frames, checks, "ok"),
                  kinds={(2, 5): 9}, recipes='{ { name="Torch", known=1 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "X")))
        return "X opened crafting on the Door tile"
    s.check("r1_side_craft", c_craft)

    # 7. Y moves along the quick slots in side-on.
    def c_slots():
        frames = 10
        checks = 'need(player.slot == 2, "slot=" .. tostring(player.slot));'
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 1 then inv_add(0, 1); inv_add(1, 1); player.slot = 1 end")
        cart = mk("r1_slots", dict(side, hotbar=2), probe,
                  items='{ { name="A", kind=4, stack=5 }, { name="B", kind=4, stack=5 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "Y")))
        return "Y moved slot 1 -> 2"
    s.check("r1_side_slots", c_slots)

    # 8. An authored jump button replaces A in side-on (A does nothing, the chosen button jumps).
    def c_jump_remap():
        def run(label, inp):
            frames = 60
            checks = ('need(_saw_up == ' + ("true" if label == "X" else "false") +
                      ', "saw_up=" .. tostring(_saw_up));')
            cart = mk("r1_jump_" + label,
                      dict(side, jump=3, gravity=0.35, var_jump=0, btn_jump=6, btn_use=7),
                      probe_wrap(frames, checks, "ok"))
            run_emu(s.emu, cart, frames, inp)
        run("A", spans(span(2, 2, "A")))
        run("X", spans(span(2, 2, "X")))
        return "btn_jump=X: A inert, X jumps"
    s.check("r1_bind_jump", c_jump_remap)

    # 9. An authored action button replaces the default in side-on.
    def c_action_remap():
        def run(label, inp, want):
            frames = 20
            checks = ('need((say ~= nil) == ' + ("true" if want else "false") +
                      ', "say=" .. tostring(say ~= nil));')
            cart = mk("r1_action_" + label, dict(side, btn_action=7),
                      probe_wrap(frames, checks, "ok"),
                      who=['{k=1,id=0,x=2,y=5,face=3,act=0}'],
                      npcs='{ { name="Elder", mood=0, greeting="Hello", role=0, hp=10, damage=0 } }')
            run_emu(s.emu, cart, frames, inp)
        face = spans(span(1, 2, "RIGHT"))
        run("up", spans(face, span(5, 5, "UP")), False)
        run("y", spans(face, span(5, 5, "Y")), True)
        return "btn_action=Y: Up inert, Y talks"
    s.check("r1_bind_action", c_action_remap)

    # 10. Explicit zero binding is a real button (Left), not the default.
    def c_bind_zero():
        frames = 20
        checks = 'need(say ~= nil, "btn_action=0 (Left) did not talk");'
        game = dict(side); game["start_x"] = 2; game["btn_action"] = 0
        cart = mk("r1_bind_zero", game, probe_wrap(frames, checks, "ok"),
                  who=['{k=1,id=0,x=1,y=5,face=1,act=0}'],
                  npcs='{ { name="Elder", mood=0, greeting="Hello", role=0, hp=10, damage=0 } }')
        run_emu(s.emu, cart, frames, spans(span(5, 5, "LEFT")))
        return "btn_action=0 (Left) talked"
    s.check("r1_bind_zero", c_bind_zero)

    # 11. Player remap menu when the game allows it: START, RIGHT changes Jump and saves.
    def c_remap_menu():
        frames = 12
        checks = (
            'need(U.log_open == true, "log did not open");\n'
            '    need(U.binds.jump == 5, "jump binding=" .. tostring(U.binds.jump));\n'
            '    save_game(); U.binds.jump = 4; resume_save();\n'
            '    need(U.binds.jump == 5, "binding did not survive save/resume: " .. tostring(U.binds.jump));'
        )
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 1 then U.load_binds() end")
        cart = mk("r1_remap_on", dict(side, players_remap=1), probe)
        run_emu(s.emu, cart, frames, spans(span(2, 2, "START"), span(5, 5, "RIGHT")))

        checks = (
            'need(U.log_open == true, "log did not open on control");\n'
            '    need(U.binds.jump == 4, "binding changed with the menu off: " .. tostring(U.binds.jump));'
        )
        probe = probe_wrap(frames, checks, "ok", extra=
                           "if _pf == 1 then U.load_binds() end")
        cart = mk("r1_remap_off", dict(side, players_remap=0), probe)
        run_emu(s.emu, cart, frames, spans(span(2, 2, "START"), span(5, 5, "RIGHT")))
        return "menu on: Jump A->B and saved; menu off: unchanged"
    s.check("r1_remap_menu", c_remap_menu)


# ---- Ruling 2: shallow-water splash noise in both views ----

def run_ruling2(s: Suite, tmp: Path):
    floor = [(x, 6) for x in range(20)]
    water = {(x, 5): 2 for x in range(3, 12)}

    def splash_case(name, base, wet, buttons, want):
        frames = 30
        checks = 'need(_splash == ' + str(want) + ', "splash noise=" .. tostring(_splash) .. " expected ' + str(want) + '");'
        extra = ("if _pf == 1 then _splash = 0 end\n"
                 "  if U.noise_t > 0 and U.noise_now > _splash then _splash = U.noise_now end")
        probe = probe_wrap(frames, checks, "ok", extra=extra)
        cart = make_cart(tmp, name, dict(base, start_x=1, start_y=5, stealth=0,
                                         noise_walk=5, noise_run=8, max_hp=100),
                         20, 10, floor, kinds=water if wet else None, probe=probe)
        run_emu(s.emu, cart, frames, spans(span(1, 30, buttons)))

    def c_topdown():
        base = {"walk": 1}
        splash_case("r2_td_wet_walk", base, True, "RIGHT", 5)
        splash_case("r2_td_dry_walk", base, False, "RIGHT", 0)
        splash_case("r2_td_wet_run", dict(base, run=2), True, "B+RIGHT", 8)
        return "top-down: wet=5, dry=0, run=8"
    s.check("r2_splash_topdown", c_topdown)

    def c_side():
        base = {"view": 1, "walk": 1}
        splash_case("r2_side_wet_walk", base, True, "RIGHT", 5)
        splash_case("r2_side_dry_walk", base, False, "RIGHT", 0)
        splash_case("r2_side_wet_run", dict(base, run=2), True, "B+RIGHT", 8)
        return "side-on: wet=5, dry=0, run=8"
    s.check("r2_splash_side", c_side)


def run_phase2(s: Suite, tmp: Path):
    # One-way Ledge: jump from below, pass through, land on top.
    def c_ledge_below():
        frames = 100
        checks = (
            'need(math.abs(player.y - 16) < 0.01, "did not land on ledge: y=" .. player.y);\n'
            '    need(player.on_ground == true, "not on ground on ledge");\n'
            '    need(_min_y < 12, "never cleared ledge top: min_y=" .. _min_y);'
        )
        cart = make_cart(tmp, "ledge_below", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 5,
            "jump": 4, "gravity": 0.35, "var_jump": 0,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(x, 3): 8 for x in range(20)},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(2, 2, "A")))
        return "passed up, landed on ledge at y=16"
    s.check("ledge_from_below", c_ledge_below)

    # Ledge never blocks sideways.
    def c_ledge_sideways():
        frames = 40
        checks = (
            'need(math.abs(player.x - 38) < 0.01, "blocked by ledge: x=" .. player.x);\n'
            '    need(player.on_ground == true, "not on ground");'
        )
        cart = make_cart(tmp, "ledge_sideways", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(x, 5): 8 for x in range(2, 6)},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(1, 30, "RIGHT")))
        return "walked through at y=40 to x=38"
    s.check("ledge_sideways", c_ledge_sideways)

    # DOWN+A drops through a Ledge instead of jumping.
    def c_ledge_drop():
        frames = 90
        checks = (
            'need(math.abs(_pre_y - 16) < 0.01, "was not standing on ledge: y=" .. _pre_y);\n'
            '    need(_pre_og == true, "not grounded on ledge before drop");\n'
            '    need(math.abs(player.y - 72) < 0.01, "did not drop to floor: y=" .. player.y);\n'
            '    need(player.on_ground == true, "not on ground after drop");\n'
            '    need(_min_y >= 15.99, "jumped instead of dropping: min_y=" .. _min_y);'
        )
        probe = probe_wrap(frames, checks, "ok",
                           extra="if _pf == 5 then _pre_y = player.y; _pre_og = player.on_ground end")
        cart = make_cart(tmp, "ledge_drop", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 2,
        }, 20, 12, [(x, 10) for x in range(20)], kinds={(x, 3): 8 for x in range(20)},
            probe=probe)
        run_emu(s.emu, cart, frames, spans(span(6, 6, "DOWN+A")))
        return "dropped from ledge y=16 to floor y=72"
    s.check("ledge_drop", c_ledge_drop)

    # Top-down still ignores Ledge exactly as it does today.
    def c_ledge_topdown():
        frames = 30
        checks = (
            'need(math.abs(player.x - 28) < 0.01, "top-down blocked by ledge: x=" .. player.x);\n'
            '    need(math.abs(player.y - 40) < 0.01, "top-down y=" .. player.y);'
        )
        cart = make_cart(tmp, "ledge_topdown", {
            "walk": 1, "start_x": 1, "start_y": 5,
        }, 20, 10, kinds={(x, 5): 8 for x in range(2, 6)},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(1, 20, "RIGHT")))
        return "ignored, x=28"
    s.check("ledge_topdown_ignored", c_ledge_topdown)

    # Floor is air, not ground.
    def c_tile_floor():
        frames = 60
        checks = (
            'need(math.abs(player.y - 72) < 0.01, "floor blocked or held: y=" .. player.y);\n'
            '    need(player.on_ground == true, "not on bottom boundary");'
        )
        cart = make_cart(tmp, "tile_floor", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
        }, 12, 10, probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)
        return "fell through Floor cells to boundary y=72"
    s.check("tile_floor", c_tile_floor)

    # Shallow water: non-solid, horizontal speed halved.
    def c_tile_water():
        def run_x(water):
            frames = 35
            checks = 'need(player.on_ground == true, "not on ground");'
            probe = probe_wrap(frames, checks, "x=%.4f", "")
            probe = probe.replace('print(string.format("PROBE x=%.4f"))',
                                  'print(string.format("PROBE x=%.4f", player.x))')
            kinds = {(x, 5): 2 for x in range(2, 7)} if water else None
            cart = make_cart(tmp, "tile_water" if water else "tile_water_dry", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
            }, 20, 10, [(x, 6) for x in range(20)], kinds=kinds, probe=probe)
            pr = run_emu(s.emu, cart, frames, spans(span(1, 30, "RIGHT")))
            return float(pr[-1]["x"])
        dry = run_x(False)
        wet = run_x(True)
        if abs(dry - 38) > 0.01:
            raise AssertionError(f"dry x={dry}, expected 38")
        if not (wet < dry - 8 and wet > 15):
            raise AssertionError(f"water x={wet}, dry={dry} (not both moving and slowed)")
        return f"dry x={dry:.2f} water x={wet:.2f}"
    s.check("tile_water", c_tile_water)

    # Slow tile halves speed and ignores the authored percent (same as top-down).
    def c_tile_slow():
        def run_x(percent):
            frames = 35
            checks = 'need(player.on_ground == true, "not on ground");'
            probe = probe_wrap(frames, checks, "x=%.4f", "")
            probe = probe.replace('print(string.format("PROBE x=%.4f"))',
                                  'print(string.format("PROBE x=%.4f", player.x))')
            kinds = {(x, 5): 6 for x in range(2, 7)}
            kv = {(x, 5): percent for x in range(2, 7)}
            cart = make_cart(tmp, f"tile_slow_{percent}", {
                "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
            }, 20, 10, [(x, 6) for x in range(20)], kv=kv, kinds=kinds, probe=probe)
            pr = run_emu(s.emu, cart, frames, spans(span(1, 30, "RIGHT")))
            return float(pr[-1]["x"])
        x100 = run_x(100)
        x25 = run_x(25)
        if not (x100 < 30 and x100 > 15):
            raise AssertionError(f"slow x={x100}, expected slowed but moving")
        if abs(x100 - x25) > 0.01:
            raise AssertionError(f"slow percent changed speed: 100={x100} 25={x25}")
        return f"kv100 x={x100:.2f} kv25 x={x25:.2f}"
    s.check("tile_slow", c_tile_slow)

    # Deep water stays solid: blocks walking and can be landed on.
    def c_tile_deep():
        frames = 50
        checks = (
            'need(math.abs(player.x - 32) < 0.01, "walked into Deep: x=" .. player.x);\n'
            '    need(player.on_ground == true, "not on ground");'
        )
        cart = make_cart(tmp, "tile_deep_wall", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(5, 5): 3},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(1, 40, "RIGHT")))

        frames = 80
        checks = (
            'need(math.abs(player.y - 40) < 0.01, "did not land on Deep: y=" .. player.y);\n'
            '    need(player.on_ground == true, "not on ground on Deep");'
        )
        cart = make_cart(tmp, "tile_deep_floor", {
            "view": 1, "walk": 1, "start_x": 3, "start_y": 1,
        }, 20, 16, kinds={(3, 6): 3}, probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)
        return "blocked at x=32 and landed at y=40"
    s.check("tile_deep", c_tile_deep)

    # Hurts: per-second value from kv, default 1.
    def c_tile_hurt():
        frames = 22
        checks = (
            'need(math.abs(player.hp - 89) < 0.2, "hp=" .. player.hp .. " expected 89");\n'
            '    need(player.dead == false, "should not be dead");'
        )
        cart = make_cart(tmp, "tile_hurt", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 5, "max_hp": 100,
        }, 20, 10, [(x, 6) for x in range(20)], kv={(2, 5): 30}, kinds={(2, 5): 4},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)
        return "hp 100 -> 89 over 22 frames (kv=30)"
    s.check("tile_hurt", c_tile_hurt)

    # Heals: per-second value from kv, clamped to max_hp.
    def c_tile_heal():
        frames = 32
        checks = 'need(math.abs(player.hp - 65.5) < 0.5, "hp=" .. player.hp .. " expected 65.5");'
        probe = probe_wrap(frames, checks, "ok", extra="if _pf == 1 then player.hp = 50 end")
        cart = make_cart(tmp, "tile_heal", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 5, "max_hp": 100,
        }, 20, 10, [(x, 6) for x in range(20)], kv={(2, 5): 30}, kinds={(2, 5): 5}, probe=probe)
        run_emu(s.emu, cart, frames)

        checks = (
            'need(player.hp <= 100.0001, "healed above max: " .. player.hp);\n'
            '    need(math.abs(player.hp - 100) < 0.01, "did not clamp at max: " .. player.hp);'
        )
        probe = probe_wrap(frames, checks, "ok", extra="if _pf == 1 then player.hp = 99 end")
        cart = make_cart(tmp, "tile_heal_clamp", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 5, "max_hp": 100,
        }, 20, 10, [(x, 6) for x in range(20)], kv={(2, 5): 600}, kinds={(2, 5): 5}, probe=probe)
        run_emu(s.emu, cart, frames)
        return "50 -> 65.5 at kv=30; clamped at 100"
    s.check("tile_heal", c_tile_heal)

    # Cover hides under stealth; Door stays non-solid and out of scope.
    def c_tile_cover_door():
        frames = 20
        checks = 'need(player_hidden() == true, "not hidden on Cover");'
        cart = make_cart(tmp, "tile_cover", {
            "view": 1, "walk": 1, "start_x": 2, "start_y": 5, "stealth": 1,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(2, 5): 7},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)

        checks = 'need(player_hidden() == false, "hidden outside Cover");'
        cart = make_cart(tmp, "tile_cover_out", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 5, "stealth": 1,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(2, 5): 7},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)

        frames = 30
        checks = (
            'need(math.abs(player.x - 28) < 0.01, "Door blocked: x=" .. player.x);\n'
            '    need(math.abs(player.y - 40) < 0.01, "y=" .. player.y);'
        )
        cart = make_cart(tmp, "tile_door", {
            "view": 1, "walk": 1, "start_x": 1, "start_y": 5,
        }, 20, 10, [(x, 6) for x in range(20)], kinds={(2, 5): 9},
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(1, 20, "RIGHT")))
        return "Cover hidden; Door walked through x=28"
    s.check("tile_cover_door", c_tile_cover_door)

    # Box edge scan for large players: single mid-span floor/wall/ceiling.
    def c_large_mid():
        for ps, sx in ((16, 9), (32, 8), (64, 6)):
            frames = 80
            ey = 80 - ps
            checks = (
                f'need(math.abs(player.y - {ey}) < 0.01, "psize={ps} y=" .. player.y .. " expected {ey}");\n'
                '    need(player.on_ground == true, "not on ground");'
            )
            cart = make_cart(tmp, f"large_mid_{ps}", {
                "view": 1, "walk": 1, "start_x": sx, "start_y": 0,
            }, 20, 16, [(10, 10)], psize=ps, probe=probe_wrap(frames, checks, "ok"))
            run_emu(s.emu, cart, frames)
        return "16/32/64 landed on single mid-span tile"
    s.check("large_player_mid_tile", c_large_mid)

    def c_large_wall_ceiling():
        frames = 90
        checks = (
            'need(math.abs(player.x - 16) < 0.01, "wall x=" .. player.x .. " expected 16");\n'
            '    need(math.abs(player.y - 48) < 0.01, "y=" .. player.y);\n'
            '    need(player.on_ground == true, "not on ground");'
        )
        cart = make_cart(tmp, "large_wall", {
            "view": 1, "walk": 1, "start_x": 0, "start_y": 5,
        }, 20, 16, [(x, 14) for x in range(20)], kinds={(10, 8): 1}, psize=64,
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(1, 60, "RIGHT")))

        frames = 90
        checks = (
            'need(_min_y >= 39.999, "through ceiling: min_y=" .. _min_y);\n'
            '    need(_min_y <= 40.5, "never reached ceiling: min_y=" .. _min_y);\n'
            '    need(math.abs(player.y - 48) < 0.01, "did not land: y=" .. player.y);'
        )
        cart = make_cart(tmp, "large_ceiling", {
            "view": 1, "walk": 1, "start_x": 6, "start_y": 6,
            "jump": 5, "gravity": 0.35, "var_jump": 0,
        }, 20, 16, [(x, 14) for x in range(20)], kinds={(10, 4): 1}, psize=64,
            probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames, spans(span(2, 2, "A")))
        return "64px wall x=16; ceiling min_y=40"
    s.check("large_player_wall_ceiling", c_large_wall_ceiling)

    # Vertical camera follow on a tall map, 60 fps and 30 fps, with top clamp.
    def c_camera_tall():
        for fps in (None, 0):
            frames = 60
            checks = (
                'need(math.abs(_cam_min - 110) < 0.01, "cam min=" .. _cam_min .. " expected 110");\n'
                '    need(math.abs(cam.y - 120) < 0.01, "cam y=" .. cam.y .. " expected 120");'
            )
            game = {"view": 1, "walk": 1, "gravity_on": 0, "camera": 1,
                    "start_x": 1, "start_y": 30}
            if fps is not None:
                game["fps"] = fps
            cart = make_cart(tmp, f"camera_tall_{fps}", game, 20, 60,
                             probe=probe_wrap(frames, checks, "ok"))
            run_emu(s.emu, cart, frames, spans(span(1, 10, "UP"), span(31, 40, "DOWN")))

        frames = 10
        checks = 'need(math.abs(cam.y - 240) < 0.01, "cam clamp=" .. cam.y .. " expected 240");'
        cart = make_cart(tmp, "camera_tall_clamp", {
            "view": 1, "walk": 1, "gravity_on": 0, "camera": 1,
            "start_x": 1, "start_y": 50,
        }, 20, 60, probe=probe_wrap(frames, checks, "ok"))
        run_emu(s.emu, cart, frames)
        return "follow 120->110->120 at 60/30 fps; clamp 240"
    s.check("camera_vertical", c_camera_tall)


# ---- exporter keep-zero tests -----------------------------------------------------

def export_project(moonstudio: Path, tmp: Path, name: str, field: str, explicit_zero: bool,
                   start_x: int, start_y: int) -> Path:
    proj_dir = tmp / f"proj_{name}"
    proj_dir.mkdir(parents=True, exist_ok=True)
    hello = (ROOT / "sdk" / "examples" / "hello").read_text(encoding="utf-8") if False else None
    text = (ROOT / "sdk" / "examples" / "hello" / "hello.moonstudio").read_text(encoding="utf-8")
    text = text.replace("player_size = 1", "player_size = 0")
    text = text.replace("walk = 0.9", "walk = 1")
    text = text.replace("run = 1.6", "run = 1")
    text = text.replace("start_x = 4", f"start_x = {start_x}")
    text = text.replace("start_y = 4", f"start_y = {start_y}")
    extra = "view = 1\n"
    if explicit_zero:
        extra += f"{field} = 0\n"
    text = text.replace("start_y = %d\n" % start_y, "start_y = %d\n%s" % (start_y, extra))
    proj = proj_dir / "proj.moonstudio"
    proj.write_text(text, encoding="utf-8")
    shutil.copyfile(ROOT / "sdk" / "examples" / "hello" / "hello.moonstudio.world",
                    proj_dir / "proj.moonstudio.world")
    out = proj_dir / "out"
    p = subprocess.run([str(moonstudio), "proj.moonstudio", "--export", "out"],
                       cwd=str(proj_dir), capture_output=True, text=True, errors="replace")
    if p.returncode != 0 or not (out / "data.lua").exists():
        raise RuntimeError(f"export failed rc={p.returncode}: {p.stdout}\n{p.stderr}")
    return out / "data.lua"


def exported_probe(emu: Path, tmp: Path, name: str, data_file: Path, solid, probe: str,
                   frames: int, input_script: str = ""):
    d = tmp / f"probe_{name}"
    d.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(data_file, d / "data.lua")
    make_map(d, 20, 16, solid)
    engine = ENGINE.read_text(encoding="utf-8")
    (d / "main.lua").write_text(engine + probe, encoding="utf-8")
    return run_emu(emu, d, frames, input_script)


def run_exports(s: Suite, tmp: Path):
    if s.moonstudio is None:
        raise RuntimeError("--moonstudio is required for exporter keep-zero tests")

    def data_has_field(data_file: Path, key: str) -> bool:
        txt = data_file.read_text(encoding="utf-8")
        m = re.search(r"\b" + re.escape(key) + r"=([-0-9.]+),", txt)
        if not m:
            return False
        return float(m.group(1)) == 0.0

    # gravity_on=0 (flight) vs absent (falls).
    def c_exp_gravity_on():
        for side, explicit in (("zero", True), ("absent", False)):
            df = export_project(s.moonstudio, tmp, f"grav_{side}", "gravity_on", explicit, 1, 1)
            present = data_has_field(df, "gravity_on")
            if explicit and not present:
                raise AssertionError("explicit gravity_on=0 not written to data.lua")
            if not explicit and present:
                raise AssertionError("absent gravity_on was written to data.lua")
            frames = 60
            if explicit:
                checks = 'need(math.abs(player.y - 16) < 0.01, "flight y=" .. player.y);\n    need(player.on_ground == false, "flight on_ground");'
                probe = probe_wrap(frames, checks, "y=%.4f", "")
                probe = probe.replace('print(string.format("PROBE y=%.4f"))',
                                      'print(string.format("PROBE y=%.4f", player.y))')
                pr = exported_probe(s.emu, tmp, f"grav_{side}", df,
                                    [(x, 6) for x in range(20)], probe, frames)
                if abs(float(pr[-1]["y"]) - 16) > 0.01:
                    raise AssertionError(f"flight y={pr[-1]['y']}")
            else:
                checks = 'need(math.abs(player.y - 40) < 0.01, "default fall y=" .. player.y);\n    need(player.on_ground == true, "default fall not grounded");'
                probe = probe_wrap(frames, checks, "y=%.4f", "")
                probe = probe.replace('print(string.format("PROBE y=%.4f"))',
                                      'print(string.format("PROBE y=%.4f", player.y))')
                pr = exported_probe(s.emu, tmp, f"grav_{side}", df,
                                    [(x, 6) for x in range(20)], probe, frames)
                if abs(float(pr[-1]["y"]) - 40) > 0.01:
                    raise AssertionError(f"default fall y={pr[-1]['y']}")
        return "zero=flight absent=falls"
    s.check("export_gravity_on", c_exp_gravity_on)

    # coyote=0 (no grace) vs absent (6 frames).
    def c_exp_coyote():
        for side, explicit in (("zero", True), ("absent", False)):
            df = export_project(s.moonstudio, tmp, f"coy_{side}", "coyote", explicit, 3, 5)
            present = data_has_field(df, "coyote")
            if explicit and not present:
                raise AssertionError("explicit coyote=0 not written to data.lua")
            if not explicit and present:
                raise AssertionError("absent coyote was written to data.lua")
            frames = 30
            checks = "need(player.x > 63, 'did not leave ledge: x=' .. player.x);"
            probe = probe_wrap(frames, checks, "saw_up=%s", "")
            probe = probe.replace('print(string.format("PROBE saw_up=%s"))',
                                  'print(string.format("PROBE saw_up=%s", tostring(_saw_up)))')
            inp = spans(span(1, 16, "RIGHT"), span(19, 19, "A"))
            pr = exported_probe(s.emu, tmp, f"coy_{side}", df,
                                [(x, 11) for x in range(8)], probe, frames, inp)
            saw = pr[-1]["saw_up"] == "true"
            if explicit and saw:
                raise AssertionError("explicit coyote=0 jumped after the ledge")
            if not explicit and not saw:
                raise AssertionError("absent coyote default 6 did not jump 3 frames after the ledge")
        return "zero=no jump absent=jump at 3f"
    s.check("export_coyote", c_exp_coyote)

    # var_jump=0 (fixed height) vs absent (default 1: hold higher than tap).
    def c_exp_var_jump():
        def run(side, explicit, inp):
            df = export_project(s.moonstudio, tmp, f"vj_{side}", "var_jump", explicit, 1, 5)
            present = data_has_field(df, "var_jump")
            if explicit and not present:
                raise AssertionError("explicit var_jump=0 not written to data.lua")
            if not explicit and present:
                raise AssertionError("absent var_jump was written to data.lua")
            frames = 90
            checks = 'need(math.abs(player.y - 80) < 0.01, "did not land y=" .. player.y);'
            probe = probe_wrap(frames, checks, "rise=%.4f", "")
            probe = probe.replace('print(string.format("PROBE rise=%.4f"))',
                                  'print(string.format("PROBE rise=%.4f", 80 - _min_y))')
            pr = exported_probe(s.emu, tmp, f"vj_{side}", df,
                                [(x, 11) for x in range(20)], probe, frames, inp)
            return float(pr[-1]["rise"])
        hold = spans(span(2, 40, "A"))
        tap = spans(span(2, 2, "A"))
        zh, zt = run("zero", True, hold), run("zero", True, tap)
        if abs(zh - zt) > 1:
            raise AssertionError(f"explicit var_jump=0 hold {zh} != tap {zt}")
        ah, at = run("absent", False, hold), run("absent", False, tap)
        if not ah > at + 5:
            raise AssertionError(f"absent var_jump default 1 hold {ah} not above tap {at}")
        return f"zero hold={zh:.2f} tap={zt:.2f}; absent hold={ah:.2f} tap={at:.2f}"
    s.check("export_var_jump", c_exp_var_jump)

    # jump=0 (cannot jump) vs absent (default 3 tiles).
    def c_exp_jump():
        for side, explicit in (("zero", True), ("absent", False)):
            df = export_project(s.moonstudio, tmp, f"jmp_{side}", "jump", explicit, 1, 5)
            present = data_has_field(df, "jump")
            if explicit and not present:
                raise AssertionError("explicit jump=0 not written to data.lua")
            if not explicit and present:
                raise AssertionError("absent jump was written to data.lua")
            frames = 80
            if explicit:
                checks = 'need(math.abs(_min_y - 80) < 0.01, "jump=0 still moved: min_y=" .. _min_y);'
                probe = probe_wrap(frames, checks, "rise=%.4f", "")
                probe = probe.replace('print(string.format("PROBE rise=%.4f"))',
                                      'print(string.format("PROBE rise=%.4f", 80 - _min_y))')
                inp = spans(span(2, 40, "A"))
                pr = exported_probe(s.emu, tmp, f"jmp_{side}", df,
                                    [(x, 11) for x in range(20)], probe, frames, inp)
                if abs(float(pr[-1]["rise"])) > 0.01:
                    raise AssertionError(f"jump=0 rise={pr[-1]['rise']}")
            else:
                checks = (
                    'local rise = 80 - _min_y;\n'
                    '    need(rise > 20 and rise < 24.5, "default jump rise=" .. rise);'
                )
                probe = probe_wrap(frames, checks, "rise=%.4f", "")
                probe = probe.replace('print(string.format("PROBE rise=%.4f"))',
                                      'print(string.format("PROBE rise=%.4f", 80 - _min_y))')
                inp = spans(span(2, 40, "A"))
                pr = exported_probe(s.emu, tmp, f"jmp_{side}", df,
                                    [(x, 11) for x in range(20)], probe, frames, inp)
                if not (20 < float(pr[-1]["rise"]) < 24.5):
                    raise AssertionError(f"default jump rise={pr[-1]['rise']}")
        return "zero=no jump absent=default 3 tiles"
    s.check("export_jump", c_exp_jump)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--emu", required=True, help="path to moonboy-emu")
    ap.add_argument("--moonstudio", help="path to moonstudio, needed for exporter tests")
    args = ap.parse_args()
    emu = Path(args.emu).resolve()
    moonstudio = Path(args.moonstudio).resolve() if args.moonstudio else None
    s = Suite(emu, moonstudio)
    with tempfile.TemporaryDirectory(prefix="mb_platformer_") as td:
        tmp = Path(td)
        run_phase1(s, tmp)
        run_phase2(s, tmp)
        run_ruling1(s, tmp)
        run_ruling2(s, tmp)
        if moonstudio is not None:
            try:
                run_exports(s, tmp)
            except Exception as exc:
                s.failed += 1
                print(f"FAIL export_suite: {exc}")
    print(f"{s.passed} passed, {s.failed} failed")
    return 1 if s.failed else 0


if __name__ == "__main__":
    sys.exit(main())
