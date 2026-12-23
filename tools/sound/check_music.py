#!/usr/bin/env python3
"""Checks music packs (src/bof2_music.c) by measuring the sound the game makes; nothing is played.

usage: check_music.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data EMPTY_DIR --state 7_save.sav [--port N] [--live]

Makes a pack of pure tones (our own, track N = 300 + 40 N Hz), runs check_music.lua with the mix recorded to a WAV
file, and looks for the expected tone, and for no other track's tone, at every AT line. Needs numpy.
A recording reads the tracks in step with the game. --live runs at normal speed and takes the sound a sound card would
get (SDL's disk driver, silent), which is the way with the reader thread, as players have it. About three minutes.
"""
import argparse, os, re, struct, subprocess, sys, wave
from pathlib import Path
import numpy as np

HERE = Path(__file__).resolve().parent
RATE, FPS, SECONDS, MISSING = 48000, 60.0988, 6, (34,)


def make_pack(folder):
    folder.mkdir(parents=True, exist_ok=True)
    t = np.arange(SECONDS * 44100) / 44100
    for n in range(1, 48):
        if n in MISSING:
            continue
        w = (8000 * np.sin(2 * np.pi * (300 + 40 * n) * t)).astype("<i2")
        (folder / f"bof2_msu-{n}.pcm").write_bytes(b"MSU1" + struct.pack("<I", 44100) + np.repeat(w, 2).tobytes())


def tones(x):
    """amplitude of each track's tone in a mono second"""
    x = x[:RATE] * np.hanning(len(x[:RATE]))
    s = np.abs(np.fft.rfft(x)) * 4 / len(x)
    return {n: s[(300 + 40 * n) * len(x) // RATE] for n in range(1, 48)}, s


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--port", default="4640")
    ap.add_argument("--live", action="store_true")
    a = ap.parse_args()
    data = Path(a.data)
    make_pack(data / "music")
    (data / "config.ini").write_text("[Graphics]\nOutputMethod = SDL-Software\n")   # recording has no window
    wav = data / "music.wav"
    env = dict(os.environ, SNESRECOMP_CAPTURE_WAV=str(wav), BOF2_SOUND_LOG="1")
    raw, size_at = data / "live.raw", {}
    if a.live:
        env.pop("SNESRECOMP_CAPTURE_WAV")
        env.update(LUAROUTE_LIVE="1", SDL_AUDIO_DISK_OUTPUT_FILE=str(raw))
    p = subprocess.Popen([sys.executable, "-u", str(HERE.parent / "route/lua/luaroute.py"), "--exe", a.exe, "--rom", a.rom,
                        "--data", a.data, "--port", a.port, "--state", a.state,
                        str(HERE.parent / "route/lua/check_music.lua")], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
    out = []
    for line in p.stdout:
        sys.stdout.write(line)
        out.append(line)
        m = re.search(r"AT (\d+) ", line)
        if m and a.live:
            size_at[int(m[1])] = raw.stat().st_size
    code, out = p.wait(), "".join(out)
    if a.live:
        m = re.search(r"file \[.*format=(?:SDL_AUDIO_)?(\S+) channels=2 freq=(\d+)", (data / "game.log").read_text(errors="replace"))
        kind = {"S16LE": "<i2", "F32LE": "<f4"}[m[1]]
        x = np.fromfile(raw, kind).reshape(-1, 2).astype(float).mean(1) * (32768 if kind == "<f4" else 1)
        if int(m[2]) != RATE:
            x = np.interp(np.arange(int(len(x) * RATE / int(m[2]))) * int(m[2]) / RATE, np.arange(len(x)), x)
        scale = RATE / int(m[2]) / (2 * np.dtype(kind).itemsize)
    else:
        with wave.open(str(wav)) as w:
            x = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2).astype(float).mean(1)
    bad = code != 0
    length = RATE * 3 // 4 if a.live else RATE
    full = 0
    for line in out.splitlines():
        m = re.search(r"AT (\d+) (\d+) (.*)", line)
        if not m:
            continue
        frame, want, what = int(m[1]), int(m[2]), m[3]
        at = int(size_at[frame] * scale + 0.15 * RATE) if a.live else int(frame / FPS * RATE)   # live: past the stream's delay
        t, _ = tones(x[at:at + length])
        heard = [n for n in t if t[n] > 2500]
        rms = np.sqrt((x[at:at + length] ** 2).mean())
        ok = heard == ([want] if want else [])
        if "50%" in what:
            heard = [n for n in t if t[n] > 1200]
            ok = heard == [want] and 0.4 < t[want] / full < 0.6
        elif want:
            full = t[want]
        if "sound effect" in what:   # the sound of that second beyond a pure tone of that level
            rest = np.sqrt(max(0, rms ** 2 - t[want] ** 2 / 2))
            what += f" ({rest:.0f} beside the track)"
            ok = ok and rest > 100
        bad |= not ok
        print(f"{'PASS' if ok else 'FAIL'} {what}: tracks heard {heard}, level {t.get(want, 0):.0f}, all sound {rms:.0f}")
    # AfterBattle: the first battle's cave track goes on where it was, the second's starts again
    log = (data / "game.log").read_text(errors="replace")
    at = [float(v) for v in re.findall(r"song \$14: track 4 .* from ([\d.]+) s", log)]
    at = next((at[i:i + 2] for i in range(len(at)) if at[i] > 1), at)   # the resumed one and the next
    ok = len(at) == 2 and at[0] > 1 and at[1] == 0 and '"dispatch_misses":0' in log
    bad |= not ok
    print(f"{'PASS' if ok else 'FAIL'} after a battle: goes on from {at[:1]} s, starts again from {at[1:]} s; 0 dispatch misses")
    print("FAIL music" if bad else "PASS music")
    sys.exit(bad)


if __name__ == "__main__":
    main()
