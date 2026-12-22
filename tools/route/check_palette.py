#!/usr/bin/env python3
"""Checks palette packs (src/bof2_palette.c); nothing is shown.

usage: check_palette.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data EMPTY_DIR --state late45.sav [--port N]

1. check_palette.lua uses SAVE PALETTES in the field and in a battle.
2. A pack is made of every sprite palette it wrote, red and blue changed over, with one broken line in it.
3. check_palette_2.lua, in a new start of the game, switches the pack on and off and takes pictures.
4. Two runs of the same steps, pack on and pack off from config.ini, must leave the same memory at every frame.
"""
import argparse, os, re, subprocess, sys
from pathlib import Path

LUA = Path(__file__).resolve().parent / "lua"
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(("PASS " if ok else "FAIL ") + what)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--port", default="4640")
    ap.add_argument("--wide", default="", help="widescreen shape, such as 32:9")
    a = ap.parse_args()
    data = Path(a.data).resolve()
    (data / "packs").mkdir(parents=True, exist_ok=True)
    where = data / "where.lua"
    where.write_text('OUT = "%s/"\n' % data.as_posix())

    def run(script, pack="off", log=None):
        (data / "config.ini").write_text(f"[Gameplay]\nPalettePack = {pack}\n")
        env = dict(os.environ, **({"BOF2_HASH_LOG": str(log)} if log else {}), **({"BOF2_WS": a.wide} if a.wide else {}))
        r = subprocess.run([sys.executable, str(LUA / "luaroute.py"), "--exe", a.exe, "--rom", a.rom, "--data", str(data),
                            "--port", a.port, "--state", a.state, str(where), str(LUA / script)], env=env, capture_output=True, text=True)
        print(r.stdout + r.stderr)
        check(r.returncode == 0, f"{script}, pack {pack}")

    run("check_palette.lua")
    lines = []
    for n, words in ((1, ["sprites around"]), (2, ["fighter 1 of the party", "Sniphead"])):
        f = data / f"packs/palettes-{n}.txt"
        text = f.read_text() if f.exists() else ""
        check(text.count("#slot ") == 16 and "\nslot" not in text, f"listing {n}: 16 palettes, all commented")
        for w in words:
            check(w in text, f"listing {n} names: {w}")
        for h, colours in re.findall(r"#slot any (\w+) ([^\n]+)", text):
            swap = [int(c, 16) for c in colours.split()]
            lines.append(f"slot any {h} " + " ".join(f"{(c & 31) << 10 | c & 0x3E0 | c >> 10:04X}" for c in swap))
    (data / "packs/swap.txt").write_text("name: swap\nauthor: check\n" + "\n".join(lines) + "\nslot 99 broken\n")
    run("check_palette_2.lua")
    logs = [data / "off.hash", data / "on.hash"]
    run("check_palette_3.lua", "off", logs[0])
    run("check_palette_3.lua", "swap", logs[1])
    a_, b_ = [p.read_text().splitlines() if p.exists() else [] for p in logs]
    check(len(a_) > 300 and a_ == b_, f"same memory with the pack on and off ({len(a_)} and {len(b_)} frames)")
    print("failed" if bad else "all passed", bad)
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
