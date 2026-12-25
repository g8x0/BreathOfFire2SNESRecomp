#!/usr/bin/env python3
"""Checks the jukebox (src/bof2_jukebox.c) by measuring what it renders; nothing is played.

usage: check_jukebox.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data DIR --state 7_save.sav

1. Every song gives sound, and none has a gap where its fade begins.
2. In the settings menu: two songs are played, the menu is closed, and the game's own sound before and after must be the
same, sample for sample, as in a run where the menu was only opened and closed.
"""
import argparse, os, subprocess, sys, wave
from pathlib import Path
import numpy as np


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--jukebox-row", type=int, default=28,
                    help="presses of Down from the top of the menu to JUKEBOX; changes when the menu gets another page")
    a = ap.parse_args()
    exe, data, bad = str(Path(a.exe).resolve()), Path(a.data).resolve(), False
    data.mkdir(parents=True, exist_ok=True)

    def say(ok, what):
        nonlocal bad
        bad |= not ok
        print(("PASS " if ok else "FAIL ") + what)

    quiet, cut = [], []
    for t in range(17, 64):
        r = subprocess.run([exe, "--jukebox", str(t), "--seconds", "12", "--loops", "1", "--rom", a.rom], capture_output=True)
        x = np.frombuffer(r.stdout, "<i2").astype(float)
        if len(x) < 32000 or x.std() < 300:
            quiet.append(t)
        level = np.abs(x[:len(x) // 1024 * 1024].reshape(-1, 1024)).max(1)      # blocks of 512 samples, as rendered
        if ((level[1:-1] == 0) & (level[:-2] > 500) & (level[2:] > 500)).any():
            cut.append(t)
    say(not quiet, f"47 songs give sound{'; silent: ' + str(quiet) if quiet else ''}")
    say(not cut, f"no silent block between two loud ones{'; songs: ' + str(cut) if cut else ''}")

    (data / "config.ini").write_text("[Graphics]\nOutputMethod = SDL-Software\n")
    heard = {}
    down = "D," * a.jukebox_row
    for name, script in (("with", down + "A,D,D,D,D,D,A," + "W," * 16 + "D,A," + "W," * 12 + "B,W,B"), ("without", "W,B")):
        wav = data / f"menu-{name}.wav"
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", SNESRECOMP_SETTINGS_OPEN_AT="100",
                   SNESRECOMP_SETTINGS_SCRIPT=script, SNESRECOMP_CAPTURE_WAV=str(wav))
        r = subprocess.run([exe, "--no-launcher", "--unpaced", "--rom", a.rom, "--data-dir", str(data), "--load-state", a.state,
                            "--exit-at-frame", "400"], env=env, capture_output=True, text=True, errors="replace")
        with wave.open(str(wav)) as w:
            rate, heard[name] = w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2)
        if name == "with":
            say(r.stderr.count("[jukebox] song") == 2, "two songs started from the menu")
    x, y = heard["with"], heard["without"]
    n = min(len(x), len(y))
    head = int(np.argmax(np.append((x[:n] != y[:n]).any(1), True)))
    tail = int(np.argmax(np.append((x[-n:][::-1] != y[-n:][::-1]).any(1), True)))
    say(head + tail >= len(y), f"the game's own sound is the same before ({head / rate:.1f} s) and after ({tail / rate:.1f} s)")
    middle = x[head:len(x) - tail].astype(float)
    say(len(middle) > rate and middle.std() > 300, f"{len(middle) / rate:.1f} s of songs in between, level {middle.std():.0f}")
    print("FAIL jukebox" if bad else "PASS jukebox")
    sys.exit(bad)


if __name__ == "__main__":
    main()
