#!/usr/bin/env python3
"""The playtest diagnostics (src/bof2_playtest.c): off without diagnostics/on.txt, and complete with it. Nothing is shown or heard.

usage: check_playtest.py --exe EXE --rom ROM --data DIR --state STATE

STATE: on the field. The same keys are pressed in both copies: B (mark), N (note), comma (copy for the agent), and a mark
over the settings menu. Off: no folder and no file.
"""
import argparse, os, re, shutil, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

KEYS = "wait 200\nkey b 3\nwait 30\nkey n 3\nwait 30\nkey , 3\nwait 270\nquit\n"
bad = False


def say(ok, what):
    global bad
    bad |= not ok
    print(("PASS " if ok else "FAIL ") + what)


def play(a, name, script, on):
    d = Path(a.data).resolve() / name
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    if on:
        (d / "diagnostics").mkdir()
        (d / "diagnostics" / "on.txt").write_text("on\n")
    (d / "s.txt").write_text(script)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", BOF2_DIAG_NOTE="the well is odd", BOF2_DIAG_PANEL_MARK="1",
               SNESRECOMP_SETTINGS_OPEN_AT="400", SNESRECOMP_SETTINGS_SCRIPT="W,W,W,B", BOF2_HASH_LOG=str(d / "hash.csv"))
    env.pop("BOF2_DIAG_DIR", None)
    r = subprocess.run([str(Path(a.exe).resolve()), "--no-launcher", "--unpaced", "--rom", a.rom, "--data-dir", str(d), "--load-state",
                        a.state, "--script", str(d / "s.txt")], env=env, capture_output=True, text=True, errors="replace", timeout=100)
    (d / "log.txt").write_text(r.stderr)
    return d, r


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    a = ap.parse_args()
    with ThreadPoolExecutor(2) as pool:
        (off, r0), (on, r1) = pool.map(lambda j: play(a, *j), (("off", KEYS, False), ("on", KEYS, True)))
    say(r0.returncode == 0 and r1.returncode == 0, f"both end by themselves ({r0.returncode}, {r1.returncode})")
    say("[playtest]" not in r0.stderr and not (off / "diagnostics").exists() and not list(off.rglob("mark-*")), "a player's copy: the keys do nothing and no folder appears")
    d = on / "diagnostics"
    marks = sorted(d.glob("mark-*.sav"))
    log = "".join(p.read_text(errors="replace") for p in d.glob("session-*.txt"))
    say("[playtest]" in r1.stderr and len(marks) == 2 and all(m.stat().st_size > 200000 for m in marks), f"{len(marks)} marks with their save states")
    say(len(re.findall(r" MARK \w+ .*#1\n", log)) == 1 and "#2 panel=settings menu" in log and " MAP " in log and "# build " in log, "the session log: build, map, both marks, the second over the menu")
    for m in marks:
        raw = m.with_suffix(".bmp").read_bytes() if m.with_suffix(".bmp").exists() else b""
        clip = m.with_name(m.stem + "-motion")
        pics = sorted(clip.glob("*.png"))
        say(len(raw) > 100000 and len(set(raw[54:])) > 8 and len(pics) == 90 and all(p.stat().st_size > 200 for p in pics),
            f"{m.stem}: picture {struct.unpack('<ii', raw[18:26]) if raw else None}, {len(pics)} pictures before it")
    text = "".join(p.read_text(errors="replace") for p in d.glob("mark-*-prompt.md"))
    say("the well is odd" in text and "MARK 1" in text and marks and marks[0].name in text, "the text for the agent has the note and the files")
    say(all(list(d.glob(g)) for g in ("inputs-*.txt", "hashes-*.txt")), "the buttons and the hashes are recorded")
    print("FAIL playtest" if bad else "PASS playtest")
    sys.exit(bad)


if __name__ == "__main__":
    main()
