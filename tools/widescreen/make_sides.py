"""Make src/bof2_battle_sides.c: how each battle ground goes on past its left and right edge.

    python make_sides.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom <your ROM> --state <a save state in the field>
                         --work <folder for scratch files> [--port 4714] [--only 2D8,2DC]

Runs the game to every ground, solves the sides with make_sides.c (clang must be on the PATH), writes the table and
<work>/sheet-*.png to look at. The table holds positions only: "this side cell copies picture cell n".
No tile, colour or map of the game is in it. --only draws those grounds and leaves the table alone.
"""
import argparse, ctypes, os, struct, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
SIDE, ROWS, COLS = 36, 20, 32    # 36 columns: 32:9 with square pixels shows 34, and a hit shakes the ground
NEAR = 28                        # the columns the settings below were picked for; the others go on from them
P = ctypes.c_void_p
# 2C4 is one boss as large as the picture. The others are the title logo, which no battle uses.
SKIP = {0x2C4, 0x2E3, 0x2E5, 0x2ED, 0x2EF, 0x2F1, 0x2FA, 0x2FD}
# Settings tried on every side; which one a side uses was picked by eye. T is the toolkit's own solver.
SET = {
    "A": dict(want=360, pw=.08, edge=9., hold=3.), "B": dict(want=100, pw=.05, edge=9., hold=3.),
    "C": dict(want=160, pw=.02, edge=9., hold=1.), "D": dict(want=390, pw=.05, edge=9., hold=0.),
    "E": dict(want=390, pw=.15, edge=9., hold=12.),
}
GROUNDS = [k for k in range(0x2BB, 0x300) if k not in SKIP]
LEFT = dict(zip(GROUNDS, "BTTTT"
                         "TBCTBAADEBAABAAAABBBEAAAEADAABCAACCCBAACAAAAAAABAAAACABE"))
RIGHT = dict(zip(GROUNDS, "TDATT"
                          "AAAAEBAEAATAADEAAADAETCCABDDATCAAABADADDCDAADADCDADAETBE"))
# (first column, last column, first row, last row) a side never copies: things there should be only one of.
KEEP = {
    (0x2C5, 0): [(1, 18, 0, 11), (4, 18, 12, 14)], (0x2C5, 1): [(1, 18, 0, 14)],
    (0x2F5, 0): [(1, 18, 0, 11), (4, 18, 12, 14)], (0x2F5, 1): [(1, 18, 0, 14)],
    (0x2D8, 0): [(3, 31, 9, 19), (0, 31, 12, 19)],
    (0x2E6, 1): [(0, 25, 0, 16)],                                          # the water ends at the rock
}


# Their map holds more pictures, shown in turn or later in the fight (the ground cracks, the forest burns, the water
# drains). A side copies the same places in each of them.
FRAMES = {k: (0, 21, 42) for k in (0x2EE, 0x2F0, 0x2F2, 0x2F7, 0x2FB, 0x2FF)} | {0x2E6: (0, 32)}
# The view travels over all 64 rows of these, from row 20 down and round to row 19: one tall picture.
TALL = {0x2E1: ("A", "A"), 0x2E2: ("A", "A")}


def ground(state, at=None, ROWS=ROWS):
    """The ground's 32x20 tilemap entries and its picture, from the picture memory in a save state."""
    b = state.read_bytes()
    i = b.index(b"PPU0") + 8
    regs, cg, v = b[i:i + 64], np.frombuffer(b[i + 64:i + 576], "<u2"), np.frombuffer(b[i + 64 + 0x420:i + 64 + 0x10420], "<u2")
    base, tiles = (regs[6] & 0xFC) << 8, (regs[10] & 15) << 12
    high = 64 if regs[6] & 2 else 32
    first = ((regs[22] | regs[23] << 8) + 4 >> 3) % high       # a few grounds start further down in their map
    if at is not None: first = at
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
    ROWS = len(pic) // 8
    lift = (pic.astype(np.float32) / 255) ** .6 * 255      # dark cuts show more than their numbers say
    f = lambda q: q.reshape(ROWS, 8, COLS, 8, 3).transpose(0, 2, 1, 3, 4).reshape(ROWS * COLS, 192)
    return np.ascontiguousarray(f(lift))


def turn(side):
    """A left side back to front, with the picture cells counted from the right."""
    return (side // COLS * COLS + COLS - 1 - side % COLS)[:, ::-1].astype(np.int16)


def solve(lib, pic, left, how, keep, near=None):
    ROWS = len(pic) // 8
    o, ban = SET[how], np.zeros(ROWS * COLS, np.uint8)
    for x0, x1, y0, y1 in keep:
        for r in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): ban[r * COLS + (COLS - 1 - x if left else x)] = 1
    F = ctypes.c_float
    pix = cells(pic[:, ::-1] if left else pic)
    def run(side, have, kept):
        out, seam = np.zeros((ROWS, side), np.int16), np.zeros((ROWS, side), np.float32)
        lib.solve(pix.ctypes.data_as(P), ban.ctypes.data_as(P), side, min(o["want"], 200) if ROWS > 20 else o["want"], F(o["pw"]), F(o["edge"]), F(o["hold"]),
                  have.ctypes.data_as(P), kept, out.ctypes.data_as(P), seam.ctypes.data_as(P))
        return out
    have = np.zeros((ROWS, SIDE), np.int16)
    have[:, :NEAR] = run(NEAR, have, 0) if near is None else turn(near) if left else near
    out = run(SIDE, np.ascontiguousarray(have), NEAR)
    return turn(out) if left else out


def by_hand(k, left, right, done):
    """What no setting gets right. The last column of the left side and column 0 of the right one touch the picture."""
    at = lambda col, row: row * COLS + col
    for y in range(ROWS):
        for x in range(SIDE):
            out = SIDE - x                              # how far left of the picture
            if k in (0x2D8, 0x2F5):                     # the pit's rim: a row up for every two columns
                n = (out + 1) // 2; row = y + n
                if row >= 12: left[y, x] = at(2 * n - out, row) if row < ROWS else at(0, ROWS - 1)
                elif k == 0x2F5: left[y, x] = at(0, 0)
            if k == 0x2C5:                              # the same place as 2C0, in the dark and with a boss in it
                col, row = done[0x2C0][0][y, x] % COLS, done[0x2C0][0][y, x] // COLS
                left[y, x] = at(col, row) if y > 8 and not (col in range(1, 19) and row < 15) else at(0, 0)
            if k in (0x2C0, 0x2D1) and x < 8:           # the far end goes on at the slope of the eight columns before it
                left[y, x] = left[y + 2 if y + 2 < ROWS else y, x + 8]
            if k == 0x2D3 and y >= 11 and left[y, x] < at(0, 12) and left[y, x] % COLS < 10: left[y, x] = at(2 + x % 4, 16)      # wall in the corn
            if k == 0x2D3:                              # the wall and its foot, a row lower for every four columns, behind the corn
                n = (out + 3) // 4; col = 4 * n - out; sy, sx = left[y, x] // COLS, left[y, x] % COLS
                corn = sy >= (14 if sx < 2 else 15 if sx < 6 else 16 if sx < 10 else 17 if sx < 14 else 19)      # no soil between its leaves
                if y - n <= 11 and not corn: left[y, x] = at(col, max(y - n, 7))
            if k == 0x2C2 and y >= 16 and x >= 18:      # floor in front of the wall, and the pipe down to the box
                n = (out + 7) // 8
                if x >= 24 and y >= 17: left[y, x] = at(8 + 8 * n - out, y - 2 * n - 2)
                elif x < 24: left[y, x] = left[y - 6, x]
            if k == 0x2D3 and x >= NEAR: right[y, x] = right[max(y - 2, 0), x - 8]
            if k == 0x2C9 and 10 <= x < 18 and 1 <= y < 7: left[y, x] = left[y, x + 8]      # half a statue: floor instead
            if k == 0x2F7 and x < 16 and y > 11: left[y, x] = left[ROWS - 3, 0]             # crumbs in the pit
            if k == 0x2CF:                              # two walks leave to the right, nothing between them
                n = x // 4 + 1; col = 28 + x % 4
                right[y, x] = at(col, y + n) if y + n <= 6 else at(col, y - n) if y - n >= 7 else at(0, 0)
            if k == 0x2EC:                              # walks over a pit: every edge moves a row for every four columns
                n = (out + 3) // 4; col = 4 * n - out
                left[y, x] = (at(col, min(y + n, 19)) if y + n >= (14 if n > 5 and col > 1 else 13) else at(0, 0) if y < n else at(col, y - n))
                n = x // 4 + 1; col = 28 + x % 4
                right[y, x] = at(col, y + n) if y + n <= 5 else at(col, y - n) if y - n >= 7 else at(col, 6)
            if k == 0x2BB:                              # a wall in front, a row up for every four columns, on its own foot
                n = (out + 3) // 4; col = 4 * n - out; row = y + n
                if row >= 22: left[y, x] = at(16 + col, row - 16)
                elif row >= 14:
                    row = row if row < ROWS else row - 3
                    left[y, x] = at(1 if col == 3 and row > 15 else col, row)
            if k == 0x2BC:                              # two walls: bricks, a foot a row lower for every four columns, floor
                n = (out + 3) // 4; col = 4 * n - out
                if y - n < 6: left[y, x] = at(col, y & 1)
                elif y - n < 9: left[y, x] = at(col, y - n)
                n = x // 4; col = x % 4
                if y - n >= 11: right[y, x] = at(28 + col, y - n - 1)
                else: right[y, x] = at(24 + col, 6) if (y + n) % 2 == 0 else at(20 if col == 0 else 24 + col, 5)
            if k in (0x2BD, 0x2DA):                     # a walk along a pit: three edges, all a row lower for every four columns
                up = 2 if k == 0x2DA else 0             # (2DA: the same place, two rows higher)
                n = x // 4 + 1; col = 28 + x % 4; row = y - n + up
                right[y, x] = (at(col, max(y - n, 0)) if row <= 7 or row >= 11 else at(6 + x, y + 6 + up) if n == 1
                               else at(10 + x % 4, row + 8))
            if k == 0x2FC and x < SIDE - 4 and y > 16: left[y, x] = left[y - 3, x]         # tops of blocks cut off by the box: floor instead
            if k == 0x2D7:                              # the same pit with floor behind it up to the wall
                n = x // 4 + 1; row = y - n
                right[y, x] = (at(28 + x % 4, row) if row >= 9 else at(6 + x, y + 8) if row >= 5 and n == 1
                               else at(10 + x % 4, row + 10) if row >= 5 else at(24, 2) if x == y == 0
                               else at(20 + x % 12, 12 + y % 3))
            if k == 0x2CC:                              # left of the gate the church wall goes on, a row lower for every four columns
                n = (out + 3) // 4; col = 4 * n - out; row = y - n
                if row <= 8: left[y, x] = at(24 + col, max(row, 4))
            if k == 0x2DB:                              # the rug goes on along the kerb, a row lower for every four columns
                n = (out + 3) // 4; col = 4 * n - out; row = y - n
                if row <= 10: left[y, x] = at(col, row) if row >= 3 else at(0, 2)
            if k == 0x2DC:                              # the wall without its ivy, a row lower for every four columns
                n = x // 4 + 1; col = 28 + x % 4; row = y - n
                right[y, x] = at(20 + x % 6, y % 4) if row < 2 else at(col, row if row not in (3, 4, 5) else 8 - row % 2)
            if k == 0x2CE:                              # a statue every eight columns, two rows lower each time
                n, o = divmod(out - 1, 8); row = y - 2 * n
                a = at(31 - o, row) if o < 2 and row < 12 else at(7 - o, row - 2)
                left[y, x] = a if a >= 0 else at(28, 0)
                n, o = divmod(x, 8); row = y - 2 * n
                a = at(o, row) if o < 2 and row < 12 else at(24 + o, row - 2)
                right[y, x] = a if a >= 0 else at(28, 0)
    if k == 0x2E7:                                      # the front of every pillar goes on up to the top
        for x in range(SIDE):
            for y in range(1, ROWS):
                col, row = right[y, x] % COLS, right[y, x] // COLS
                if row == 7 and 24 <= col < 28:
                    for up in range(y): right[up, x] = at(col, max(7 - y + up, up % 4 if y - up > 7 else 0))
        for x in range(24):                             # the wall's foot goes on, a row lower for every four columns
            n = (27 - x) // 4
            left[:, x] = [left[y - n if y >= n else y, x + 4 * n] for y in range(ROWS)]
    return left, right


def cliff(left):
    """2E2: the sunlit edge goes up a row for every three columns, and the light on the stone goes with it."""
    for y in range(ROWS):
        for x in range(SIDE):
            n = (SIDE - x + 2) // 3; col = 3 * n - SIDE + x; row = y + n
            lit = left[y, x] // COLS in range(4, 7) and left[y, x] % COLS < 7
            if 4 <= row < 7: left[y, x] = row * COLS + col
            elif row >= 7 and lit: left[y, x] = (7 + y % 2) * COLS + col
    return left


def toolkit(lib, ent, pic, left):
    class Ext(ctypes.Structure):
        _fields_ = [("head", ctypes.c_int * 3), ("score", ctypes.c_float * 2), ("side", ctypes.c_uint16 * 1024 * 2)]
    o, e, p = Ext(), np.ascontiguousarray(ent), np.ascontiguousarray(pic)
    assert lib.toolkit(e.ctypes.data_as(P), p.ctypes.data_as(P), COLS, ROWS, NEAR, ctypes.byref(o))
    first = {int(v): i for i, v in reversed(list(enumerate(ent.flat)))}
    return np.array([first[v] for v in o.side[0 if left else 1][:ROWS * NEAR]]).reshape(ROWS, NEAR)


def fnv(ent):
    h = 0xCBF29CE484222325
    for e in ent.flat: h = ((h ^ int(e)) * 0x100000001B3) & (1 << 64) - 1
    return h


def draw(pic, side):
    tile = lambda c: pic[c // COLS * 8:][:8, c % COLS * 8:][:, :8]
    return np.concatenate([np.concatenate([tile(int(c)) for c in r], 1) for r in side], 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for n in ("exe", "rom", "state", "work"): ap.add_argument("--" + n, required=True)
    ap.add_argument("--port", type=int, default=4714); ap.add_argument("--only")
    a = ap.parse_args()
    work = Path(a.work).resolve(); states = work / "states"; states.mkdir(parents=True, exist_ok=True)
    want = [k for k in GROUNDS if (not a.only or f"{k:03X}" in a.only.split(","))]
    if any(not (states / f"{k:03X}.sav").exists() for k in want):
        runs = []
        for half in (0, 1):
            script = work / f"grounds{half}.lua"
            script.write_text(f'OUT="{states.as_posix()}/" STATE="{Path(a.state).resolve().as_posix()}" FIRST={(0x2BB, 0x2E0)[half]} '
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
    tall = work / "tall.dll"
    for out, more in ((dll, []), (tall, ["-DROWS=64"])):
        subprocess.run(["clang", "-O3", "-march=native", "-ffast-math", "-w", "-shared", *more, f"-I{run}", f"-I{run / 'snes'}", "-o", str(out), str(glue)], check=True)
    lib, high = ctypes.CDLL(str(dll)), ctypes.CDLL(str(tall))
    table, shots, done = [], [], {}
    for k in want:
        if k in TALL:
            ent, pic, first = ground(states / f"{k:03X}.sav", 20, 64)
            side = [solve(high, pic, not i, TALL[k][i], []) for i in (0, 1)]
            if k == 0x2E2: side[0] = cliff(np.array(side[0]))
            table.append((k, fnv(ent[:ROWS]), first, side))
            Image.fromarray(np.concatenate([draw(pic, side[0]), pic, draw(pic, side[1])], 1)).save(work / f"tall-{k:03X}.png")
            continue
        ent, pic, first = ground(states / f"{k:03X}.sav", FRAMES.get(k, (None,))[0])
        side = [solve(lib, pic, not i, "A", KEEP.get((k, i), []), toolkit(lib, ent, pic, not i)) if how == "T" else solve(lib, pic, not i, how, KEEP.get((k, i), []))
                for i, how in enumerate((LEFT[k], RIGHT[k]))]
        side = done[k] = by_hand(k, *(np.array(q) for q in side), done)
        assert max(q.max() for q in side) < ROWS * COLS
        for at in FRAMES.get(k, (first,)):
            ent, pic, _ = ground(states / f"{k:03X}.sav", at)
            table.append((k, fnv(ent), at, side))
            shots.append((f"{k:03X} {at}", np.concatenate([draw(pic, side[0]), pic, draw(pic, side[1])], 1)[:152]))
    for i in range(0, len(shots), 16):
        some = shots[i:i + 16]; w, high = some[0][1].shape[1] + 8, 166
        sheet = Image.new("RGB", (2 * w, high * ((len(some) + 1) // 2))); d = ImageDraw.Draw(sheet)
        for j, (name, im) in enumerate(some):
            sheet.paste(Image.fromarray(im), (j % 2 * w, j // 2 * high + 12)); d.text((j % 2 * w, j // 2 * high), name, fill=(255, 255, 0))
        sheet.save(work / f"sheet-{i // 16}.png")
    if a.only: return
    text = ["/* Made by tools/widescreen/make_sides.py. For each battle ground: a hash of its tilemap, the map row it starts at and, row by row, which cell",
            " * of the picture each of the 36 cells to the left and to the right copies. Two letters a cell, 36 * a + b with",
            " * 0-9 A-Z a-z for 0 to 61: row * 32 + column. Nothing is mirrored. Positions only; nothing of the game is in here. */",
            '#include "bof2_battle_sides.h"', "", "const Bof2BattleSides kBof2BattleSides[] = {"]
    dig = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
    word = lambda r: "".join(dig[int(c) // 36] + dig[int(c) % 36] for c in r)
    for k, h, first, (l, r) in table:
        text.append(f"    {{0x{h:016X}ull, {first}, {len(l)}, /* {k:03X} */ (const char *const[][2]){{")
        text += [f'        {{"{word(l[y])}", "{word(r[y])}"}},' for y in range(len(l))]
        text.append("    }},")
    text += ["};", f"const int kBof2BattleSidesCount = {len(table)};", ""]
    (ROOT / "src/bof2_battle_sides.c").write_text("\n".join(text), encoding="utf-8", newline="\n")
    print(f"{len(want)} grounds, {len(table)} pictures written")


main()
