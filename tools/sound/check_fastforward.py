#!/usr/bin/env python3
"""Checks what fast-forward sounds like (src/bof2_ffaudio.c) by measuring it; nothing is played.

usage: check_fastforward.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data DIR --state 7_save.sav

Holds fast-forward for about 15 seconds at 4x on a silent audio device, in HomeTown and then, still fast-forwarding, in
a cave. With NORMAL TEMPO the sound handed to the device is compared with the jukebox's rendering of the two songs: it
must be the same music at the same speed. SPED UP and MUTE must hand over nothing of their own. Needs numpy.
"""
import argparse, os, re, struct, subprocess, sys
from pathlib import Path
import numpy as np

RATE = 32000
# HomeTown, 4x; then the doorstep of map $2B, as a door would ask for it ($5030 map, $5033/$5036 place, $5038 facing)
SCRIPT = """wait 180
turbo on
wait 1200
poke 0C9B 0200
poke 5030 2B00
poke 5033 {x}
poke 5036 {y}
poke 5038 02
poke 0C80 00
wait 2400
turbo off
wait 60
quit
"""


def match(piece, song):
    """best normalised correlation of a piece of sound anywhere in a song"""
    piece, n = piece - piece.mean(), len(piece)
    size = 1 << (len(song) + n).bit_length()
    c = np.fft.irfft(np.fft.rfft(song, size) * np.conj(np.fft.rfft(piece, size)), size)[:len(song) - n]
    cum = np.concatenate([[0], np.cumsum(song ** 2)])
    e = np.sqrt((cum[n:n + len(c)] - cum[:len(c)]) * (piece ** 2).sum()) + 1
    i = int(np.argmax(c / e))
    return c[i] / e[i], i / RATE


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    a = ap.parse_args()
    exe, data = str(Path(a.exe).resolve()), Path(a.data)
    data.mkdir(parents=True, exist_ok=True)
    songs = {}
    for t in (0x13, 0x14):
        r = subprocess.run([exe, "--jukebox", str(t), "--seconds", "100", "--loops", "3", "--rom", a.rom], capture_output=True)
        songs[t] = np.frombuffer(r.stdout, "<i2").reshape(-1, 2).astype(float).mean(1)
    (data / "ff.txt").write_text(SCRIPT.format(x="9801", y="6C01"))
    bad = False
    for mode, name in enumerate(("normal tempo", "sped up", "mute")):
        (data / "config.ini").write_text(f"[General]\nTurboSpeed=4\n[Sound]\nFastForwardMusic={mode}\n")
        raw = data / f"ff{mode}.raw"
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", BOF2_FFAUDIO_LOG="1", BOF2_SOUND_LOG="1",
                   BOF2_FF_DUMP_SHADOW=str(raw))
        r = subprocess.run([exe, "--no-launcher", "--rom", a.rom, "--data-dir", str(data), "--load-state", a.state,
                            "--script", str(data / "ff.txt")], env=env, capture_output=True, text=True, errors="replace")
        (data / f"ff{mode}.log").write_text(r.stderr)
        x = np.frombuffer(raw.read_bytes(), "<i2").reshape(-1, 2).astype(float).mean(1)
        leaks = len(re.findall("published .* while suppressed", r.stderr))
        if mode:
            ok = len(x) == 0 and leaks == 0
            print(f"{'PASS' if ok else 'FAIL'} {name}: {len(x)} samples of the second chip")
        else:
            town, town_at = match(x[RATE:3 * RATE], songs[0x13])
            # The recording holds the song's loop three times, so look where this piece belongs, not for the best of the three.
            near = max(0, int((town_at + 1.95) * RATE))
            town2, town2_at = match(x[3 * RATE:5 * RATE], songs[0x13][near:near + 2 * RATE + RATE // 10])
            town2_at += near / RATE
            cave, _ = match(x[-3 * RATE:-RATE], songs[0x14])
            gone = re.search(r"underruns (\d+)", r.stderr)
            steady = abs(town2_at - town_at - 2) < .02
            ok = min(town, town2, cave) > .9 and steady and leaks == 0 and gone and gone[1] == "0"
            print(f"{'PASS' if ok else 'FAIL'} {name}: {len(x) / 32040:.1f} s; town song {town:.2f} and {town2:.2f} "
                  f"({town2_at - town_at:.2f} s later, 2 expected), cave song {cave:.2f}; underruns {gone and gone[1]}")
        bad |= not ok
    # a music pack: 2400 frames at 4x are about 10 seconds, and so much of the track must have been played, not 40
    (data / "pack" / "music").mkdir(parents=True, exist_ok=True)
    (data / "pack" / "config.ini").write_text("[General]\nTurboSpeed=4\n")
    (data / "pack" / "music" / "bof2_msu-3.pcm").write_bytes(b"MSU1" + struct.pack("<I", 0) + bytes(44100 * 4 * 90))
    (data / "pack" / "ff.txt").write_text("wait 120\nturbo on\nwait 2400\nturbo off\nwait 60\nquit\n")
    r = subprocess.run([exe, "--no-launcher", "--rom", a.rom, "--data-dir", str(data / "pack"), "--load-state", a.state,
                        "--script", str(data / "pack" / "ff.txt")], env=dict(os.environ, SDL_VIDEODRIVER="dummy",
                        SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", BOF2_FFAUDIO_LOG="1"), capture_output=True, text=True, errors="replace")
    at = [float(v) for v in re.findall(r"pack track at ([\d.]+) s", r.stderr)]
    ok = len(at) == 2 and 9 < at[1] - at[0] < 13
    bad |= not ok
    print(f"{'PASS' if ok else 'FAIL'} a music pack keeps its speed: from {at[:1]} to {at[1:]} s in about 10 s")
    print("FAIL fast-forward" if bad else "PASS fast-forward")
    sys.exit(bad)


if __name__ == "__main__":
    main()
