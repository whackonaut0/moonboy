#!/usr/bin/env python3
"""Top-down frame-trace regression: the same scripted input must give the same trace.

The side-on path is added beside the top-down player update. This test records player
x/y, camera x/y and HP for 120 scripted frames in three top-down carts: view absent at
60 fps, view=0 at 60 fps, and view absent at 30 fps. A fourth cart walks through shallow
water with stealth off and the standard noise settings (noise_walk=3, noise_run=8), and
also traces the noise timer (noise_now, noise_t) so the shallow-water splash path cannot
change silently. The baseline was captured before Phase 1 of the platformer build; the
text must stay byte-identical after every phase, and the water section was added later
without changing any existing section.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENGINE = ROOT / "moonstudio" / "engine2.lua"
BASELINE = ROOT / "tests" / "topdown_trace_baseline.txt"
MAP_W, MAP_H = 60, 45
FRAMES = 120
INPUT = "0-24:RIGHT;25-44:RIGHT+DOWN;45-79:RIGHT;80-119:LEFT"


def lua_string(data: bytes) -> str:
    return '"' + "".join("\\%03d" % b for b in data) + '"'


def make_cart(tmp: Path, name: str, view: int | None, fps: int | None,
              water: bool = False, engine_text: str | None = None) -> Path:
    d = tmp / name
    d.mkdir()
    kf = bytearray(MAP_W * MAP_H)
    for y in range(16, 31):
        kf[y * MAP_W + 30] = 1          # solid wall
    if water:
        for y in range(19, 24):
            for x in range(23, 30):
                if kf[y * MAP_W + x] == 0:
                    kf[y * MAP_W + x] = 2   # shallow water on the walking path
    else:
        kf[20 * MAP_W + 24] = 4          # hurt tile on the walking line
    g = bytes(MAP_W * MAP_H * 2)
    gp = bytes(MAP_W * MAP_H)

    game = [
        'title="Trace"', "walk=1.0", "run=1.8", "diagonals=1", "accel=0", "friction=0",
        "max_hp=6", "iframes=30", "stealth=0", "crouch=0", "aim=0", "camera=1",
        "deadzone=0", "start_x=22", "start_y=20", "knockback=1",
    ]
    if water:
        # The standard noise settings are present and consistent; stealth is off so the
        # shallow-water splash path is the only source of noise and its effect is visible.
        game += ["noise_walk=3", "noise_run=8", "noise_shot=22"]
    if view is not None:
        game.append(f"view={view}")
    if fps is not None:
        game.append(f"fps={fps}")

    data = (
        "return {\n"
        " game = { " + ", ".join(game) + " },\n"
        " psize=8, player_pal=0, ui_pal=0,\n"
        " maps = { {w=%d,h=%d,name=\"Trace\"} },\n"
        " enemies={}, npcs={}, mounts={}, weapons={}, projectiles={}, items={},\n"
        " effects={}, statuses={}, quests={}, recipes={}, crops={}, factions={},\n"
        " vars={}, actions={}, talks={}, meters={}, triggers={},\n"
        " frame={}, frame_pal=0,\n"
        "}\n" % (MAP_W, MAP_H)
    )
    (d / "data.lua").write_text(data, encoding="utf-8")
    map_lua = (
        "return {\n w=%d, h=%d,\n g=%s, gp=%s, kf=%s,\n"
        " kv={}, detail=\"\", over={\"\", \"\"}, who={},\n}\n"
        % (MAP_W, MAP_H, lua_string(g), lua_string(gp), lua_string(bytes(kf)))
    )
    (d / "map0.lua").write_text(map_lua, encoding="utf-8")

    engine = engine_text if engine_text is not None else ENGINE.read_text(encoding="utf-8")
    print_fmt = "TDTRACE %d %.4f %.4f %.4f %.4f %.4f %d %d" if water else "TDTRACE %d %.4f %.4f %.4f %.4f %.4f"
    print_args = ("frame_t, player.x, player.y, cam.x, cam.y, player.hp, U.noise_now, U.noise_t"
                  if water else "frame_t, player.x, player.y, cam.x, cam.y, player.hp")
    probe = """
-- Trace probe appended in the same chunk, so it can see the engine's locals.
local _trace_base_update = _update
function _update()
  if frame_t == 69 then player.kx, player.ky = -5, 3 end
  _trace_base_update()
  print(string.format("%s",
    %s))
end
""" % (print_fmt, print_args)
    (d / "main.lua").write_text(engine + probe, encoding="utf-8")
    return d


def run_trace(emu: Path, cart: Path) -> list[str]:
    p = subprocess.run(
        [str(emu), str(cart), "--headless", "--frames", str(FRAMES), "--input", INPUT],
        capture_output=True, text=True, errors="replace",
    )
    if p.returncode != 0:
        raise RuntimeError(f"emulator exited {p.returncode}: {p.stdout}\n{p.stderr}")
    combined = p.stdout + "\n" + p.stderr
    if "state=running" not in combined:
        raise RuntimeError(f"cart did not stay running: {combined}")
    lines = [ln.strip() for ln in combined.splitlines() if ln.strip().startswith("[cart] TDTRACE ")]
    lines = [ln[len("[cart] "):] for ln in lines]
    if len(lines) != FRAMES:
        raise RuntimeError(f"expected {FRAMES} trace lines, got {len(lines)}: {p.stdout}\n{p.stderr}")
    return lines


def build_trace(emu: Path, engine_path: Path = ENGINE) -> str:
    engine_text = engine_path.read_text(encoding="utf-8")
    out = ["# Top-down frame-trace baseline. Captured before platformer Phase 1."]
    cases = [
        ("view_absent_60fps", None, None, False),
        ("view_zero_60fps", 0, None, False),
        ("view_absent_30fps", None, 0, False),
        ("view_absent_water_stealth_60fps", None, None, True),
    ]
    with tempfile.TemporaryDirectory(prefix="mb_td_trace_") as td:
        tmp = Path(td)
        for name, view, fps, water in cases:
            cart = make_cart(tmp, name, view, fps, water=water, engine_text=engine_text)
            out.append(f"[{name}]")
            out.extend(run_trace(emu, cart))
    return "\n".join(out) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--emu", required=True, help="path to moonboy-emu")
    ap.add_argument("--capture", action="store_true", help="rewrite the baseline file")
    ap.add_argument("--baseline", default=str(BASELINE))
    ap.add_argument("--engine", default=str(ENGINE), help="engine2.lua to trace (for proofs)")
    args = ap.parse_args()
    emu = Path(args.emu).resolve()
    baseline = Path(args.baseline)
    try:
        got = build_trace(emu, Path(args.engine).resolve())
    except Exception as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    if args.capture:
        baseline.write_text(got, encoding="utf-8", newline="\n")
        print(f"wrote {baseline} ({len(got.splitlines())} lines)")
        return 0
    if not baseline.exists():
        print(f"FAIL: baseline {baseline} does not exist", file=sys.stderr)
        return 1
    want = baseline.read_text(encoding="utf-8")
    if got != want:
        print("FAIL: top-down frame trace changed", file=sys.stderr)
        g = got.splitlines()
        w = want.splitlines()
        for i in range(max(len(g), len(w))):
            a = w[i] if i < len(w) else "<missing>"
            b = g[i] if i < len(g) else "<missing>"
            if a != b:
                print(f"  first difference at line {i + 1}:", file=sys.stderr)
                print(f"    baseline: {a}", file=sys.stderr)
                print(f"    current:  {b}", file=sys.stderr)
                break
        return 1
    print(f"ok   top-down frame trace is byte-identical ({len(got.splitlines())} lines)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
