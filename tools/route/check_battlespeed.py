#!/usr/bin/env python3
"""Battle speed (src/bof2_battlespeed.c), at the real pace and with a silent sound device; nothing is shown or heard.

usage: check_battlespeed.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data DIR --state STATE [--want 4]

STATE: on the field, able to fight (7_save or a late one). The same battle is played at 1x and at the wanted speed by the
same input script, both at once. Checked: only rounds are fast, never while a name or a message is up; the memory is the
same at every frame; the time saved is what the speed promises; the battle song goes on as one tune. Needs numpy.
"""
import argparse, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sound"))
from check_fastforward import RATE

START = "wait 60\npoke 0CA7 00\npoke 0CA8 FE02\npoke 12DC 00\npoke 0C86 04\nuntil 0F00 == 02 900\nforcepoke 1448 0F27\nwait 60\n"   # the first enemy stays alive
SCRIPT = START + "press a 3\nwait 27\n" * 100 + "quit\n"
bad = False


def likeness(piece, song):
    """normalised correlation of a piece of sound with every place in a song"""
    piece, n = piece - piece.mean(), len(piece)
    size = 1 << (len(song) + n).bit_length()
    c = np.fft.irfft(np.fft.rfft(song, size) * np.conj(np.fft.rfft(piece, size)), size)[:len(song) - n]
    cum = np.concatenate([[0], np.cumsum(song ** 2)])
    return c / (np.sqrt((cum[n:n + len(c)] - cum[:len(c)]) * (piece ** 2).sum()) + 1)


def one_tune(x, song):
    """Pieces of 2 s against the song: each at its best place, and each where it must be if nothing was skipped. The fight's
    noises are in x too, so a piece is like the song only in part; the two numbers must agree."""
    c = [likeness(x[i:i + 2 * RATE], song) for i in range(RATE // 2, len(x) - 2 * RATE, 2 * RATE)]
    n = min(map(len, c)) - 2 * RATE * len(c)
    at = int(np.argmax(sum(k[2 * RATE * i:2 * RATE * i + n] for i, k in enumerate(c))))
    return [(k.max(), k[max(0, at + 2 * RATE * i - 64):at + 2 * RATE * i + 64].max()) for i, k in enumerate(c)]


def say(ok, what):
    global bad
    bad |= not ok
    print(("PASS " if ok else "FAIL ") + what)


def play(a, speed):
    d = Path(a.data).resolve() / f"x{speed}"
    d.mkdir(parents=True, exist_ok=True)
    (d / "config.ini").write_text(f"[Gameplay]\nBattleSpeed={speed - 1}\nTextSpeed=0\n")
    (d / "s.txt").write_text(SCRIPT)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", BOF2_BATTLE_SPEED_LOG="1", BOF2_FFAUDIO_LOG="1",
               BOF2_HASH_LOG=str(d / "hash.csv"), BOF2_FF_DUMP_SHADOW=str(d / "shadow.raw"))
    t = time.monotonic()
    r = subprocess.run([str(Path(a.exe).resolve()), "--no-launcher", "--rom", a.rom, "--data-dir", str(d), "--load-state", a.state,
                        "--script", str(d / "s.txt")], env=env, capture_output=True, text=True, errors="replace", timeout=200)
    t = time.monotonic() - t
    (d / "log.txt").write_text(r.stderr)
    return t, r.stderr, (d / "hash.csv").read_text().splitlines(), d


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("exe", "rom", "data", "state"):
        ap.add_argument("--" + o, required=True)
    ap.add_argument("--want", type=int, default=4)
    a = ap.parse_args()
    songs = []
    for n in (0x17, 0x18, 0x35):   # the usual battle songs and the one this fight plays
        raw = subprocess.run([str(Path(a.exe).resolve()), "--jukebox", str(n), "--seconds", "150", "--loops", "3", "--rom", a.rom],
                             capture_output=True).stdout
        songs.append(np.frombuffer(raw, "<i2").reshape(-1, 2).astype(float).mean(1))
    with ThreadPoolExecutor(2) as pool:
        slow, fast = pool.map(lambda s: play(a, s), (1, a.want))
    say("[battlespeed]" not in slow[1], "off: the speed never changes")
    turns = [(int(f), int(s), int(p, 16), int(n, 16), int(x, 16)) for f, s, p, n, x in
             re.findall(r"\[battlespeed\] frame (\d+): (\d+) \(phase (\w+), name (\w+), text (\w+)\)", fast[1])]
    on = [t for t in turns if t[1]]
    say(len(on) > 2 and all(t[1] == a.want and t[2] == 6 and not t[3] and not t[4] for t in on), f"{len(on)} fast stretches, all in a round")
    say(len(slow[2]) > 1500 and slow[2] == fast[2], f"the same memory at every frame ({len(slow[2])} and {len(fast[2])})")
    frames = sum(e[0] - s[0] for s, e in zip(turns[::2], turns[1::2]))
    want, got = frames / 60.1 * (1 - 1 / a.want), slow[0] - fast[0]
    say(want > 3 and abs(got - want) < max(1, .12 * want), f"{frames} fast frames: {got:.1f} s saved, {want:.1f} s expected ({slow[0]:.1f} to {fast[0]:.1f} s)")
    x = np.frombuffer((fast[3] / "shadow.raw").read_bytes(), "<i2").reshape(-1, 2).astype(float).mean(1)
    held, near = fast[1].count("shadow held"), max((one_tune(x, song) for song in songs), key=lambda w: sum(p[0] for p in w))
    broken = max((one_tune(np.delete(x, slice(len(x) // 2, len(x) // 2 + RATE // 2)), song) for song in songs), key=lambda w: sum(p[0] for p in w))
    good = [sum(there > .9 * best for best, there in w) for w in (near, broken)]
    say(len(near) > 4 and good[0] == len(near) and held > 0 and good[1] < len(broken) - 1,
        f"the song is one tune: {good[0]} of {len(near)} pieces in their place, held {held} times (with half a second cut out: {good[1]})")
    print("     likeness, best and in place: " + "  ".join(f"{b:.2f} {t:.2f}" for b, t in near))
    dry = sum(int(n) for n in re.findall(r"underruns (\d+)", fast[1]))
    say(dry == 0 and "while suppressed" not in fast[1], f"no gaps in the sound ({dry})")
    print("FAIL battle speed" if bad else "PASS battle speed")
    sys.exit(bad)


if __name__ == "__main__":
    main()
