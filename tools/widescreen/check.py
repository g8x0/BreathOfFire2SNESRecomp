#!/usr/bin/env python3
"""Look at the wide picture on every map and every battle ground.

usage: check.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --state FIELD.sav --out DIR
                [--shape 32:9] [--maps 001,002 | none] [--walk 24] [--grounds all|none|2C0,2C1] [--port 4700]

Needs the Lua build and a save state where Ryu can be moved. Goes to every map a door leads to, walks right, left,
down and up, and takes a picture every few steps. Three things are checked:
  middle   the engine draws each wide line a second time at 4:3 and compares the middle 256 columns
           (SNESRECOMP_WS_CENTER=1), on every frame of the run
  sides    a side area of one picture is compared with the middle of a later one that has walked there
  blank    a side of one colour beside a middle that is not
Then every battle ground. Prints one line per map that needs a look and a summary; exits 1 when the middle differs or
the run failed. Pictures stay in DIR/pictures.
"""
import argparse, os, re, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
# Differences in the middle that were looked at and are right. 02A: the pictures are equal, the engine's check does not
# know this blend of two half-width pixels. 032: a chest 512 px away, which nine bits of X would draw a second time.
# 01B, only in the Definitive Edition: the same; 164 frames of a 4:3 and a 32:9 run are equal in the middle.
# The three grounds sway line by line, and the console shows a stray column at the edge where the ground now goes on.
KNOWN = {"01B": "OBJ", "02A": "mix", "032": "OBJ", "2CA": "BG1", "2CD": "BG1", "2D6": "BG1"}


def middle(log, run):
    """{(place, layer): frames} from the engine's [ws_center] lines; every place starts with a state load."""
    places = []
    for m in re.finditer(r"(?:shot (\w+)-|skip (\w+))", run):
        if not places or places[-1] != (m[1] or m[2]): places.append(m[1] or m[2])
    loads, out = len(places) - log.count("snapshot is") - 1, {}
    for line in log.splitlines():
        if "snapshot is" in line: loads += 1
        m = re.match(r"\[ws_center\] frame \d+: (\w+)", line)
        if m:
            k = (places[loads] if 0 <= loads < len(places) else "?", m[1])
            out[k] = out.get(k, 0) + 1
    return out


def picture(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.int16)


def pairs(shots, folder):
    """Side area of one picture against the native middle of the others: (compared pixels, different pixels)."""
    total = wrong = 0
    worst = (0, "")
    for a in shots:
        A = picture(folder / (a["name"] + ".bmp"))
        side = (A.shape[1] - 256) // 2
        if not a["wide"]:
            continue
        for b in shots:
            dx, dy = b["x"] - a["x"], b["y"] - a["y"]
            if a is b or not 24 <= abs(dx) < 256 + side or abs(dy) > 160:
                continue
            B = picture(folder / (b["name"] + ".bmp"))[:, side:side + 256]
            # b's middle covers a's columns dx..dx+255 (from a's middle's left edge)
            x0, x1 = (max(256, dx), min(256 + side, dx + 256)) if dx > 0 else (max(-side, dx), min(0, dx + 256))
            y0, y1 = max(0, dy), min(224, 224 + dy)
            if x1 - x0 < 16 or y1 - y0 < 32:
                continue
            pa = A[y0:y1, side + x0:side + x1]
            pb = B[y0 - dy:y1 - dy, x0 - dx:x1 - dx]
            bad = int((np.abs(pa - pb).sum(2) > 24).sum())
            total += pa.shape[0] * pa.shape[1]
            wrong += bad
            worst = max(worst, (bad / (pa.shape[0] * pa.shape[1]), a["name"] + " " + b["name"]))
    return total, wrong, worst


def blank(path):
    p = picture(path)
    side = (p.shape[1] - 256) // 2
    out = []
    for name, area, near in (("left", p[:, :side], p[:, side:side + 16]), ("right", p[:, -side:], p[:, side + 240:side + 256])):
        flat = (area == area[0, 0]).all()
        if flat and (np.abs(near - area[0, 0]).sum(2) > 24).mean() > 0.2:
            out.append(name)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", required=True); ap.add_argument("--rom", required=True)
    ap.add_argument("--state", required=True); ap.add_argument("--out", required=True)
    ap.add_argument("--shape", default="32:9"); ap.add_argument("--maps"); ap.add_argument("--walk", type=int, default=24)
    ap.add_argument("--grounds", default="all"); ap.add_argument("--port", type=int, default=4700)
    a = ap.parse_args()
    out = Path(a.out).resolve(); pics = out / "pictures"; pics.mkdir(parents=True, exist_ok=True)
    hexes = lambda s: "{}" if s == "none" else "{" + ",".join("0x" + v for v in s.split(",")) + "}"
    grounds = "{" + ",".join(str(v) for v in range(0x2C0, 0x300)) + "}" if a.grounds == "all" else hexes(a.grounds)
    head = (f'OUT="{pics.as_posix()}/" STATE="{Path(a.state).resolve().as_posix()}" '
            f'MAPS={hexes(a.maps) if a.maps else "nil"} WALK={a.walk} GROUNDS={grounds}\n')
    script = out / "check_run.lua"
    script.write_text(head + (Path(__file__).with_suffix(".lua")).read_text(encoding="utf-8"), encoding="utf-8")
    env = dict(os.environ, BOF2_WS=a.shape, SNESRECOMP_WS_CENTER="1", SNESRECOMP_WS_CENTER_LOG="2000")
    r = subprocess.run([sys.executable, str(ROOT / "tools/route/lua/luaroute.py"), "--exe", a.exe, "--rom", a.rom,
                        "--data", str(out / "data"), "--state", a.state, "--port", str(a.port), "--timeout", "1800",
                        str(script)], env=env, capture_output=True, text=True)
    (out / "run.txt").write_text(r.stdout + r.stderr, encoding="utf-8")
    places, bad = {}, r.returncode != 0
    if bad: print("the run failed, see", out / "run.txt")
    for m in re.finditer(r"shot (\S+) (\w+) frame=\d+ (\w+) (\d+) (\d+) camera=(-?\d+),(-?\d+) ([^\r\n]*)", r.stdout):
        name, _, kind, left, right, x, y, rest = m.groups()
        places.setdefault(name[:3], []).append(dict(name=name, x=int(x), y=int(y), kind=kind,
                                                    wide=int(left) > 0 and int(right) > 0, why=rest.split()[-1], rest=rest))
    fields = {k: v for k, v in places.items() if "-b" not in v[0]["name"]}
    stay = {k: [s for s in v if not s["wide"]] for k, v in fields.items()}
    tot = wrong = 0
    for k, v in sorted(fields.items()):
        t, w, worst = pairs(v, pics)
        tot += t; wrong += w
        note = []
        if stay[k]: note.append(f"{len(stay[k])} of {len(v)} pictures at 4:3: " + stay[k][0]["rest"])
        if t and w / t > 0.02: note.append(f"sides {100 * w / t:.1f}% different, worst {100 * worst[0]:.0f}% {worst[1]}")
        b = [s["name"] + " " + "+".join(z) for s in v if s["wide"] for z in [blank(pics / (s["name"] + ".bmp"))] if z]
        if b: note.append("one colour: " + ", ".join(b[:3]))
        if note: print(k, "; ".join(note))
    print(f"maps {len(fields)}, always wide {sum(not s for s in stay.values())}, "
          f"never wide {sum(len(s) == len(fields[k]) for k, s in stay.items())}, pictures {sum(map(len, fields.values()))}")
    if tot: print(f"sides compared with the walked-to picture: {tot} pixels, {100 * wrong / tot:.2f}% different")
    fights = {k: v for k, v in places.items() if k not in fields}
    if fights:
        print(f"battle grounds {len(fights)}, both sides from the ground's own tiles "
              f"{sum(all(s['wide'] for s in v) for v in fights.values())}; blurred: "
              + (" ".join(k for k, v in sorted(fights.items()) if not all(s['wide'] for s in v)) or "none"))
    log = (out / "data" / "game.log").read_text(encoding="utf-8", errors="replace")
    c = re.findall(r"\[ws_center\] \d+ wide lines.*", log)
    print(c[-1] if c else "no middle check in the log")
    new = 0
    for (place, layer), n in middle(log, r.stdout).items():
        ok = KNOWN.get(place) == layer
        new += not ok
        print(f"  middle: {place} {layer} on {n} frames" + (" (known, see KNOWN)" if ok else ""))
    miss = re.findall(r'"dispatch_misses":(\d+)', log)
    # Jumping straight to 1AE, a story scene without a door of its own, misses once with widescreen off as well.
    allowed = int("1AE" in fields)
    print("dispatch_misses", miss[-1] if miss else "not in the log")
    return 1 if bad or not c or new or not miss or int(miss[-1]) > allowed else 0


if __name__ == "__main__":
    sys.exit(main())
