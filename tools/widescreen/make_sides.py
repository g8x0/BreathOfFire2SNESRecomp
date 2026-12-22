"""Make src/bof2_battle_sides.c: how each battle ground goes on past its left and right edge.

    python make_sides.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom <your ROM> --state <a save state in the field>
                         --work <folder for scratch files> [--port 4714] [--only 2D8,2DC]

Runs the game to every ground, solves the sides with make_sides.c (clang must be on the PATH), writes the table and
<work>/sheet-*.png to look at. The table holds positions only: "this side cell copies picture cell n, mirrored or not".
No tile, colour or map of the game is in it. --only draws those grounds and leaves the table alone.
"""
import argparse, ctypes, os, struct, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
SIDE, ROWS, COLS = 28, 20, 32
P = ctypes.c_void_p
# 2C4 is one boss as large as the picture. The others are the title logo, which no battle uses.
SKIP = {0x2C4, 0x2E3, 0x2E5, 0x2ED, 0x2EF, 0x2F1, 0x2FA, 0x2FD}
BASE = dict(want=360, flips=1, pw=.08, edge=9., hold=3., flip=2., ban=[])
PLAIN = dict(flips=0)                       # no mirrored tiles
NARROW = dict(want=160, pw=.05)
SOFT = dict(pw=.02, hold=1.)
CLOSE = dict(edge=5., hold=0.)
DEAR = dict(flip=6.)
BOSS = dict(ban=[(1, 18, 0, 14)])           # a boss drawn into the ground: columns 1-18, rows 0-14 are never copied
# Picked by eye, left and right.
PICK = {
    0x2C3: (CLOSE, {}), 0x2C5: ({**SOFT, **BOSS}, {**PLAIN, **BOSS}), 0x2C6: (PLAIN, PLAIN), 0x2CC: (DEAR, PLAIN),
    0x2CE: (NARROW, NARROW), 0x2D3: (PLAIN, PLAIN), 0x2D5: (PLAIN, NARROW), 0x2D9: (PLAIN, PLAIN), 0x2DC: ({}, "toolkit"),
    0x2E1: (PLAIN, PLAIN), 0x2E2: (PLAIN, {}), 0x2E4: (PLAIN, NARROW), 0x2EA: (DEAR, PLAIN), 0x2F2: (PLAIN, PLAIN),
    0x2F3: (PLAIN, PLAIN), 0x2F5: ({**NARROW, **BOSS}, {**PLAIN, **BOSS}), 0x2F6: ({}, PLAIN),
    0x2FE: (dict(want=100, flips=0, pw=.05), CLOSE), 0x2FF: ({}, PLAIN),
}


def ground(state):
    """The ground's 32x20 tilemap entries and its picture, from the picture memory in a save state."""
    b = state.read_bytes()
    i = b.index(b"PPU0") + 8
    regs, cg, v = b[i:i + 64], np.frombuffer(b[i + 64:i + 576], "<u2"), np.frombuffer(b[i + 64 + 0x420:i + 64 + 0x10420], "<u2")
    base, tiles = (regs[6] & 0xFC) << 8, (regs[10] & 15) << 12
    high = 64 if regs[6] & 2 else 32
    first = ((regs[22] | regs[23] << 8) + 4 >> 3) % high       # a few grounds start further down in their map
    ent = np.array([v[base + (first + r) % high * COLS:][:COLS] for r in range(ROWS)])
    pic = np.zeros((ROWS * 8, COLS * 8, 3), np.uint8)
    for r in range(ROWS):
        for c in range(COLS):
            e = int(ent[r, c])
            w = v[[(tiles + (e & 1023) * 16 + k) & 0x7FFF for k in range(16)]]
            bits = np.unpackbits(w.view(np.uint8).reshape(16, 2), axis=1, bitorder="big").reshape(16, 2, 8)
            t = bits[:8, 0] | bits[:8, 1] << 1 | bits[8:, 0] << 2 | bits[8:, 1] << 3
            if e & 0x4000: t = t[:, ::-1]
            if e & 0x8000: t = t[::-1]
            col = cg[np.where(t, (e >> 10 & 7) * 16 + t, 0)]
            pic[r * 8:r * 8 + 8, c * 8:c * 8 + 8] = np.stack([(col >> s & 31) * 255 // 31 for s in (0, 5, 10)], -1)
    return ent, pic, first


def cells(pic):
    lift = (pic.astype(np.float32) / 255) ** .6 * 255      # dark cuts show more than their numbers say
    f = lambda q: q.reshape(ROWS, 8, COLS, 8, 3).transpose(0, 2, 1, 3, 4).reshape(ROWS * COLS, 192)
    return np.ascontiguousarray(np.concatenate([f(lift), f(lift[:, ::-1])]))


def solve(lib, pic, left, how):
    o = {**BASE, **how}
    ban = np.zeros(1280, np.uint8)
    for x0, x1, y0, y1 in o["ban"]:
        for r in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                c = 31 - x if left else x
                ban[r * 32 + c] = ban[640 + r * 32 + 31 - c] = 1
    out, seam, F = np.zeros((ROWS, SIDE), np.int16), np.zeros((ROWS, SIDE), np.float32), ctypes.c_float
    pix = cells(pic[:, ::-1] if left else pic)
    lib.solve(pix.ctypes.data_as(P), ban.ctypes.data_as(P), SIDE, o["want"], o["flips"], F(o["pw"]), F(o["edge"]),
              F(o["hold"]), F(o["flip"]), out.ctypes.data_as(P), seam.ctypes.data_as(P))
    flip, row, col = out >= 640, out % 640 // 32, out % 32
    col = np.where(flip != left, 31 - col, col)
    out = row * 32 + col + 640 * flip
    return out[:, ::-1] if left else out


def toolkit(lib, ent, pic, left):
    class Ext(ctypes.Structure):
        _fields_ = [("head", ctypes.c_int * 3), ("score", ctypes.c_float * 2), ("side", ctypes.c_uint16 * 1024 * 2)]
    o, e, p = Ext(), np.ascontiguousarray(ent), np.ascontiguousarray(pic)
    assert lib.toolkit(e.ctypes.data_as(P), p.ctypes.data_as(P), COLS, ROWS, SIDE, ctypes.byref(o))
    first = {int(v): i for i, v in reversed(list(enumerate(ent.flat)))}
    return np.array([first[v] for v in o.side[0 if left else 1][:ROWS * SIDE]]).reshape(ROWS, SIDE)


def draw(pic, side):
    tile = lambda c: pic[c % 640 // 32 * 8:][:8, c % 32 * 8:][:, :8][:, ::-1 if c >= 640 else 1]
    return np.concatenate([np.concatenate([tile(int(c)) for c in r], 1) for r in side], 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for n in ("exe", "rom", "state", "work"): ap.add_argument("--" + n, required=True)
    ap.add_argument("--port", type=int, default=4714); ap.add_argument("--only")
    a = ap.parse_args()
    work = Path(a.work).resolve(); states = work / "states"; states.mkdir(parents=True, exist_ok=True)
    want = [k for k in range(0x2C0, 0x300) if k not in SKIP and (not a.only or f"{k:03X}" in a.only.split(","))]
    if any(not (states / f"{k:03X}.sav").exists() for k in want):
        runs = []
        for half in (0, 1):
            script = work / f"grounds{half}.lua"
            script.write_text(f'OUT="{states.as_posix()}/" STATE="{Path(a.state).resolve().as_posix()}" FIRST={0x2C0 + 32 * half} '
                              f'LAST={0x2DF + 32 * half}\n' + Path(__file__).with_suffix(".lua").read_text())
            runs.append(subprocess.Popen([sys.executable, str(ROOT / "tools/route/lua/luaroute.py"), "--exe", a.exe, "--rom", a.rom,
                                          "--data", str(work / f"data{half}"), "--state", a.state, "--port", str(a.port + half),
                                          "--timeout", "150", str(script)]))
        if any([r.wait() for r in runs]): sys.exit("the game run failed")
    dll, run = work / "sides.dll", ROOT / "snesrecomp/runner/src"
    glue = work / "glue.c"
    glue.write_text(f'#include "{(ROOT / "tools/widescreen/make_sides.c").as_posix()}"\n#undef D\n#include "snes/ws_picture_extend.c"\n'
                    '__declspec(dllexport) int toolkit(const uint16_t *e, const uint8_t *p, int c, int r, int s, WsPictureExtension *o)\n'
                    '{ return WsPictureExtend(e, p, c, r, s, o); }\n')
    subprocess.run(["clang", "-O3", "-march=native", "-ffast-math", "-w", "-shared", f"-I{run}", f"-I{run / 'snes'}", "-o", str(dll), str(glue)], check=True)
    lib = ctypes.CDLL(str(dll))
    table, shots = [], []
    for k in want:
        ent, pic, first = ground(states / f"{k:03X}.sav")
        pick = PICK.get(k, ({}, {}))
        side = [toolkit(lib, ent, pic, not i) if pick[i] == "toolkit" else solve(lib, pic, not i, pick[i]) for i in (0, 1)]
        h = 0xCBF29CE484222325
        for e in ent.flat: h = ((h ^ int(e)) * 0x100000001B3) & (1 << 64) - 1
        table.append((k, h, first, side))
        shots.append((f"{k:03X}", np.concatenate([draw(pic, side[0]), pic, draw(pic, side[1])], 1)[:152]))
    for i in range(0, len(shots), 16):
        some = shots[i:i + 16]; w, high = some[0][1].shape[1] + 8, 166
        sheet = Image.new("RGB", (2 * w, high * ((len(some) + 1) // 2))); d = ImageDraw.Draw(sheet)
        for j, (name, im) in enumerate(some):
            sheet.paste(Image.fromarray(im), (j % 2 * w, j // 2 * high + 12)); d.text((j % 2 * w, j // 2 * high), name, fill=(255, 255, 0))
        sheet.save(work / f"sheet-{i // 16}.png")
    if a.only: return
    text = ["/* Made by tools/widescreen/make_sides.py. For each battle ground: a hash of its tilemap, the map row it starts at and, row by row, which cell",
            " * of the picture each of the 28 cells to the left and to the right copies. Two letters a cell, base 36:",
            " * row * 32 + column, plus 640 when the copy is mirrored. Positions only; nothing of the game is in here. */",
            '#include "bof2_battle_sides.h"', "", "const Bof2BattleSides kBof2BattleSides[] = {"]
    dig = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    word = lambda r: "".join(dig[int(c) // 36] + dig[int(c) % 36] for c in r)
    for k, h, first, (l, r) in table:
        text.append(f"    {{0x{h:016X}ull, {first}, /* {k:03X} */ {{")
        text += [f'        {{"{word(l[y])}", "{word(r[y])}"}},' for y in range(ROWS)]
        text.append("    }},")
    text += ["};", f"const int kBof2BattleSidesCount = {len(table)};", ""]
    (ROOT / "src/bof2_battle_sides.c").write_text("\n".join(text), encoding="utf-8", newline="\n")
    print(f"{len(table)} grounds written")


main()
