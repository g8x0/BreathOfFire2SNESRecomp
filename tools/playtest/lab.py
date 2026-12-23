#!/usr/bin/env python3
"""Developer test tool: put the game in a situation, then save it, take its picture or play it.

usage: lab.py --rom ROM [--exe EXE] [--state S.sav] [--out DIR] ACTIONS...

Actions, done in the order given (see README.md for the full list):
  --party Ryu,Nina   --level 30        --item 01:9     --zenny 5000    --heal
  --map 2A[,X,Y[,F]] --no-encounters   --battle 24     --menu          --wait 60
  --lua FILE         --save NAME       --shot NAME     --play

Starts from --state, or from power-on with the battery save in DIR/data/saves. Runs with no window and no
sound, except --play, which opens the game for a person at the point reached. Needs a build with
-DSNESRECOMP_ENABLE_LUA=ON -DBOF2_TEST_TOOLS=ON; player builds have none of this.
"""
import argparse, os, struct, subprocess, sys, time, zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LUA = ROOT / "tools/route/lua"
sys.path[:0] = [str(ROOT / "snesrecomp/tools"), str(LUA)]
from luaroute import connect  # noqa: E402

QUIET = dict(SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001")
LOAD = """
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
for _ = 1, 40 do if rd8(0x1D69) ~= 0 then break end press("Start", 4, 60) end
for _ = 1, 30 do if map() ~= 0x26C then break end press("A", 4, 60) end
wait_until(free, 1500, "saved game") frames(30)
"""


class Act(argparse.Action):
    def __call__(self, parser, ns, value, option=None):
        ns.acts = getattr(ns, "acts", None) or []
        ns.acts.append((self.dest, value))


def num(s, base=10):
    int(s, base)                      # raises on anything but a number: these go into Lua source
    return ("0x" if base == 16 else "") + s


def png(ppm: Path, out: Path):
    data = ppm.read_bytes()
    magic, w, h, _, pixels = data.split(maxsplit=4) if data[:2] == b"P6" else (None,) * 5
    w, h = int(w), int(h)
    pixels = data[len(data) - w * h * 3:]
    rows = b"".join(b"\0" + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    out.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                    + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    ppm.unlink()
    return w, h


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", required=True)
    ap.add_argument("--exe", default=str(ROOT / "build-lua/BreathOfFire2SNESRecomp.exe"))
    ap.add_argument("--state")
    ap.add_argument("--out", default="lab", help="folder for data, states and pictures (keep it outside the repo)")
    ap.add_argument("--port", type=int, default=4385)
    ap.add_argument("--gpu", action="store_true", help="pictures through the graphics card, in a hidden window")
    for name in ("party", "level", "item", "zenny", "map", "battle", "wait", "lua", "save", "shot"):
        ap.add_argument("--" + name, action=Act)
    for name in ("heal", "no-encounters", "menu", "play"):
        ap.add_argument("--" + name, action=Act, nargs=0)
    a = ap.parse_args()
    acts = getattr(a, "acts", None) or ap.error("nothing to do")
    out = Path(a.out).resolve()
    data = out / "data"
    data.mkdir(parents=True, exist_ok=True)
    exe = str(Path(a.exe).resolve())
    base = [exe, "--no-launcher", "--rom", str(Path(a.rom).resolve()), "--data-dir", str(data)]

    lua, shots, play, members = [], [], None, None
    if not a.state:
        lua.append(LOAD)
    def save(name):
        path = out / f"{name}.sav"
        lua.append(f'savestate.save("{path.as_posix()}") frames(2)')
        return path
    for kind, v in acts:
        if kind == "party":
            members = v.split(",")
            if not all(m.isalpha() for m in members): ap.error("--party wants names")
            lua.append("party(" + ",".join(f'"{m}"' for m in members) + ")")
        elif kind == "level":
            who = [m for m in members or ["Ryu"]]
            lua += [f'set_level("{m}", {num(v)})' for m in who]
        elif kind == "item":
            i, _, n = v.partition(":")
            lua.append(f"give({num(i, 16)}, {num(n or '1')})")
        elif kind == "zenny": lua.append(f"set_zenny({num(v)})")
        elif kind == "heal": lua.append("heal()")
        elif kind == "map":
            m, *rest = v.split(",")
            lua.append("tp(" + ", ".join([num(m, 16)] + [num(r) for r in rest]) + ")")
        elif kind == "no_encounters": lua.append("encounters(false)")
        elif kind == "battle": lua.append(f"battle({num(v, 16)}) frames(200)")
        elif kind == "menu": lua.append('frames(30) press("X", 3, 90) if mode() ~= 6 then fail("menu") end')
        elif kind == "wait": lua.append(f"frames({num(v)})")
        elif kind == "lua": lua.append(Path(v).read_text(encoding="utf-8"))
        elif kind == "save": save(v)
        elif kind == "shot": shots.append((v, save(v)))
        elif kind == "play": play = save("play")
    lua.append("print(diag())")

    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SNESRECOMP_LUA_PORT=str(a.port), SNESRECOMP_LUA_PAUSED="1", **QUIET)
    flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    with open(out / "lab.log", "w") as log:
        p = subprocess.Popen(base + ["--unpaced"] + (["--load-state", str(Path(a.state).resolve())] if a.state else []),
                             env=env, stdout=log, stderr=subprocess.STDOUT, creationflags=flags)
        try:
            with connect(a.port, p) as c:
                for lib in ("bof2.lua", "testtools.lua"):
                    c.eval((LUA / lib).read_text(encoding="utf-8"))
                text, end = c.run("\n".join(lua)).get("output") or "", time.monotonic() + 100
                while True:
                    s = c.command("status")
                    text += s.get("output") or ""
                    if s["error"] or not s["running"] or time.monotonic() > end: break
                    time.sleep(0.02)
                print(text.rstrip())
                if s["error"] or s["running"]: raise SystemExit("FAIL " + (s["error"] or "took over 100 s"))
        finally:
            p.kill(); p.wait()                # the data folder's battery save is only written on a normal exit

    for name, state in shots:
        ppm = out / f"{name}.ppm"
        env = dict(os.environ, SNESRECOMP_SCREENSHOT=str(ppm), SNESRECOMP_SCREENSHOT_FRAME="2", **QUIET)
        env.update({"SNESRECOMP_WINDOW_HIDDEN": "1"} if a.gpu else {"SDL_VIDEODRIVER": "dummy"})
        with open(out / "shot.log", "w") as log:
            subprocess.run(base + ["--unpaced", "--load-state", str(state), "--exit-at-frame", "4"], env=env,
                           stdout=log, stderr=subprocess.STDOUT, timeout=30, creationflags=flags)
        if not ppm.exists(): raise SystemExit(f"FAIL no picture for {name}: see {out / 'shot.log'}")
        print("picture %s %dx%d" % ((out / f"{name}.png",) + png(ppm, out / f"{name}.png")))
    if play:
        (data / "diagnostics").mkdir(exist_ok=True)
        (data / "diagnostics" / "on.txt").touch()     # the marking keys
        print("playing; B marks a spot in", data / "diagnostics")
        subprocess.run(base + ["--load-state", str(play)])


if __name__ == "__main__":
    main()
