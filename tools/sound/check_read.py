#!/usr/bin/env python3
"""Checks text read aloud (src/bof2_tts.c). Nothing is heard: the pages go to a text file and the voice to WAV files.

usage: check_read.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data DIR --state 7_save.sav [--port N]
"""
import argparse, os, subprocess, sys, wave, winreg
from pathlib import Path
import numpy as np

HERE = Path(__file__).resolve().parent


def voices(sub):
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, rf"SOFTWARE\Microsoft\{sub}\Voices\Tokens") as k:
            return [winreg.EnumKey(k, i) for i in range(winreg.QueryInfoKey(k)[0])]
    except OSError:
        return []


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--port", default="4640")
    a = ap.parse_args()
    data = Path(a.data).resolve()
    data.mkdir(parents=True, exist_ok=True)
    bad = False

    def say(ok, what):
        nonlocal bad
        bad |= not ok
        print(("PASS " if ok else "FAIL ") + what)

    def run(name, options, wav=False, **more):
        log, sound = data / f"{name}.txt", data / f"{name}.wav"
        for f in (log, sound):
            f.unlink(missing_ok=True)
        env = dict(os.environ, BOF2_OPTIONS=options, BOF2_TTS_LOG=str(log), **more)
        if wav:
            env["BOF2_TTS_WAV"] = str(sound)
        r = subprocess.run([sys.executable, str(HERE.parent / "route/lua/luaroute.py"), "--exe", str(Path(a.exe).resolve()),
                            "--rom", a.rom, "--data", str(data), "--port", a.port, "--state", a.state,
                            str(HERE.parent / "route/lua/check_read.lua")], env=env, cwd=data, capture_output=True, text=True)
        text = (data / "game.log").read_text(errors="replace")
        say(r.returncode == 0 and '"dispatch_misses":0' in text, f"{name}: the route ran, 0 dispatch misses" + ("" if r.returncode == 0 else r.stdout))
        for line in text.splitlines():
            if "is not mapped" in line:
                print("  " + line)
        return log.read_text(encoding="utf-8").splitlines() if log.exists() else [], sound

    first = None
    for speed, name in enumerate(("original", "fast", "instant")):
        pages, _ = run(name, f"TextSpeed={speed},ReadAloud=1")
        talk = [p for p in pages if p]
        if first is None:
            first = talk
            print("\n".join("  | " + p for p in talk))
            say(len(talk) >= 8, f"{len(talk)} pages")
        else:
            say(talk == first, f"text speed {name}: the same pages ({len(talk)})")
    for shape in ("0", "32:9"):   # pictures to look at: caption0 and 1 at 4:3, then very wide
        pages, _ = run("captions", "Captions=1", BOF2_WS=shape)
        say(not pages, f"captions alone, picture {shape}: nothing is spoken")
        for i in range(2):
            (data / f"caption{i}.bmp").replace(data / f"caption{i}-{'wide' if shape != '0' else 'plain'}.bmp")
    pages, _ = run("off", "TextSpeed=0")
    say(not pages, "off: nothing is read")
    old = voices("Speech")
    new = [v for v in voices("Speech_OneCore") if v.lower() not in [o.lower() for o in old]]
    lengths = {}
    for v, speed in [(v, 1) for v in old[:1] + new[-1:]] + [(old[0] if old else "", 3)]:
        name = f"voice-{len(lengths)}"
        _, sound = run(name, f"TextSpeed=2,ReadAloud=1,VoiceSpeed={speed},Voice={v}", wav=True)
        if not sound.exists() or bad:
            say(False, "stopped")
            sys.exit(1)
        with wave.open(str(sound)) as w:
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").astype(float)
            s = len(x) / w.getframerate()
        lengths[v, speed] = (s, x)
        say(s > 5 and x.std() > 100, f"{v} speed {speed}: {s:.0f} s of voice, level {x.std():.0f}")
    if old:
        say(lengths[old[0], 3][0] < .8 * lengths[old[0], 1][0], "fastest is shorter than normal")
    if old and new:
        a0, b0 = lengths[old[0], 1][1], lengths[new[-1], 1][1]
        say(len(a0) != len(b0), "another voice sounds different")
    print("FAIL read aloud" if bad else "PASS read aloud")
    sys.exit(bad)


if __name__ == "__main__":
    main()
