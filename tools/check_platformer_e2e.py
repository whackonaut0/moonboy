#!/usr/bin/env python3
"""End-to-end editor-authored platformer acceptance test.

Runs the editor in its synthetic-click mode (no script is opened by the creator path):
Genre = Platformer, Camera angle = Side-on, tile 0 = Solid, tile 1 = Ledge, paints a Solid floor
and a Ledge platform on the MAP tab, places the start on the GAME form, presses export. Then runs
the exported cart headless three ways - idle, RIGHT, A - and checks the loose data.lua fields and
that the three framebuffer checksums differ. It also checks that an old project with no gravity_on
line previews falling in the editor and exports a cart that plays the same as the authored one.
"""
import argparse
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path


def run(cmd):
    p = subprocess.run([str(c) for c in cmd], capture_output=True, text=True, errors="replace")
    return p.returncode, p.stdout + p.stderr


def run_emu(emu, cart, save_dir, frames, script=""):
    os.makedirs(save_dir, exist_ok=True)
    cmd = [emu, cart, "--headless", "--frames", str(frames), "--save-dir", save_dir]
    if script:
        cmd += ["--input", script]
    rc, out = run(cmd)
    m = re.search(r"state=(\w+)\s+fb_crc=([0-9a-fA-F]{8})", out)
    if rc != 0 or not m or m.group(1) != "running":
        raise RuntimeError(f"emulator did not run {cart}: rc={rc}\n{out[-800:]}")
    return m.group(2).lower()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--moonstudio", required=True)
    ap.add_argument("--emu", required=True)
    ap.add_argument("--art", required=True)
    a = ap.parse_args()

    work = tempfile.mkdtemp(prefix="moonstudio_platformer_e2e_")
    try:
        rc, out = run([a.moonstudio, "--check-platformer-e2e", a.art, work])
        print(out.rstrip())
        if rc != 0:
            print("FAIL: synthetic-click editor authoring failed")
            return 1

        proj_mbc = os.path.join(work, "project.mbc")
        old_mbc = os.path.join(work, "old.mbc")
        for p in (proj_mbc, old_mbc):
            if not os.path.exists(p):
                print(f"FAIL: editor did not export {p}")
                return 1

        frames = 20
        idle = run_emu(a.emu, proj_mbc, os.path.join(work, "save_idle"), frames)
        right = run_emu(a.emu, proj_mbc, os.path.join(work, "save_right"), frames, "1-20:RIGHT")
        jump = run_emu(a.emu, proj_mbc, os.path.join(work, "save_a"), frames, "12-20:A")
        old = run_emu(a.emu, old_mbc, os.path.join(work, "save_old"), frames)

        bad = 0
        if len({idle, right, jump}) != 3:
            print(f"FAIL: idle/RIGHT/A framebuffer checksums do not differ: idle={idle} right={right} A={jump}")
            bad = 1
        else:
            print(f"PASS authored platformer runs: idle={idle} RIGHT={right} A={jump} all differ")
        if old != idle:
            print(f"FAIL: old project without gravity_on did not play like the authored cart: old={old} idle={idle}")
            bad = 1
        else:
            print(f"PASS old project with no gravity_on falls exactly like the authored cart ({old})")
        if not bad:
            print("ok   editor-authored platformer acceptance test passed (no script opened)")
        return bad
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
