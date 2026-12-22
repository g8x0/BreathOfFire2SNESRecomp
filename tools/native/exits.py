#!/usr/bin/env python3
"""Prove the register widths of routines the analyzer gave up on, and declare them.

    python tools/native/exits.py ROM src/gen/program_manifest.json [--sizes SIZES.json] [--captures CAPTURE.json ...]

A caller can only be compiled when it is known which widths (M, X) its callee returns with. The analyzer stops
where a routine pushes a varying number of bytes, or returns through a long table. This walks every path of such a
routine: branches, jumps, the declared pointer tables, and its own callees, with a stack of the flags it saved.
When every return agrees it is written to recomp/bankNN.cfg as `exit_mx_variant`, between the marks; two different
returns become an `exit_mx_set`. Anything else (a PLP of flags it did not push, a stack switch, an undeclared jump)
is left alone.

--captures settles some of those with evidence. The code after a call was written for one width only: at another
width its operands would have another length. So when the instruction after a call was only ever executed at one
width, that is how the callee returns there. All executed call sites of a routine must agree.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RECOMP = ROOT / "recomp"
sys.path.insert(0, str(ROOT / "snesrecomp" / "recompiler"))
from tables import table_size  # noqa: E402

# $C0:0E65 ends a task, $C0:0EF6 restarts it as another, $C0:0D54 is the reset path: none returns to its caller.
NO_RETURN = {0xC00E65, 0xC00EF6, 0xC00D54}
BEGIN, END = "# >>> BEGIN proven exits (tools/native/exits.py)", "# <<< END proven exits"
BRANCH = {0x10, 0x30, 0x50, 0x70, 0x90, 0xB0, 0xD0, 0xF0}
IMM_M = {0x09, 0x29, 0x49, 0x69, 0x89, 0xA9, 0xC9, 0xE9}
IMM_X = {0xA0, 0xA2, 0xC0, 0xE0}
LEN1 = {0x08, 0x28, 0x0A, 0x18, 0x1A, 0x1B, 0x2A, 0x2B, 0x38, 0x3A, 0x3B, 0x40, 0x48, 0x4A, 0x4B, 0x58, 0x5A, 0x5B,
        0x60, 0x68, 0x6A, 0x6B, 0x78, 0x7A, 0x7B, 0x88, 0x8A, 0x8B, 0x98, 0x9A, 0x9B, 0xA8, 0xAA, 0xAB, 0xB8, 0xBA,
        0xBB, 0xC8, 0xCA, 0xCB, 0xD8, 0xDA, 0xDB, 0xE8, 0xEA, 0xEB, 0xF8, 0xFA, 0xFB, 0x0B}


def length(op, m, x):
    if op in IMM_M:
        return 2 if m else 3
    if op in IMM_X:
        return 2 if x else 3
    if op in LEN1:
        return 1
    low = op & 0x1F
    if op in (0x22, 0x5C) or low in (0x0F, 0x1F):
        return 4
    if op in (0x20, 0x4C, 0x6C, 0x7C, 0xFC, 0xDC, 0x44, 0x54, 0x62, 0x82, 0xF4) or low in (0x0C, 0x0D, 0x0E, 0x19, 0x1C, 0x1D, 0x1E):
        return 3
    return 2


class Unknown(Exception):
    pass


class Prover:
    def __init__(self, rom, tables, known, stay, sizes):
        self.sizes = sizes
        self.rom, self.tables, self.known, self.stay = rom, tables, known, stay
        self.memo, self.open = {}, set()

    def exits(self, pc, m, x):
        key = (pc, m, x)
        if key in self.known:
            return {self.known[key]}
        if key in self.memo:
            if isinstance(self.memo[key], str):
                raise Unknown(self.memo[key])
            return self.memo[key]
        if key in self.open:
            return set()                      # recursion: decided by the other paths
        if pc in NO_RETURN:
            return set()
        self.open.add(key)
        try:
            self.memo[key] = self.walk(pc, m, x)
        except Unknown as why:
            why = str(why) if len(str(why)) > 90 else f"{why} < {pc:06X}"
            self.memo[key] = why
            raise Unknown(why) from None
        finally:
            self.open.discard(key)
        return self.memo[key]

    def walk(self, pc, m, x):
        out, seen, todo = set(), set(), [(pc, m, x, ())]
        while todo:
            state = todo.pop()
            if state in seen:
                continue
            seen.add(state)
            if len(seen) > 60000:
                raise Unknown("too big")
            pc, m, x, saved = state
            bank, a = pc >> 16, pc & 0xFFFF
            at = (bank & 0x3F) << 16 | a
            if bank in (0x7E, 0x7F) or (bank < 0xC0 and a < 0x8000) or at + 4 > len(self.rom):
                raise Unknown(f"leaves ROM at {pc:06X}")
            op = self.rom[at]
            n = length(op, m, x)
            arg = int.from_bytes(self.rom[at + 1:at + n], "little")
            nxt = bank << 16 | (a + n) & 0xFFFF
            go = lambda p, mm=m, xx=x, s=saved: todo.append((p, mm, xx, s))
            if pc in NO_RETURN:
                continue
            if op in (0x00, 0x02, 0x42, 0xDB, 0xCB, 0x40):
                raise Unknown(f"BRK/COP/STP/RTI at {pc:06X}")
            if op in (0x1B, 0xFB, 0x9A):
                raise Unknown(f"stack switch at {pc:06X}")
            if op in (0x60, 0x6B):
                out.add((m, x))
            elif op in BRANCH:
                go(nxt)
                go(bank << 16 | (a + 2 + (arg ^ 0x80) - 0x80) & 0xFFFF)
            elif op == 0x80:
                go(bank << 16 | (a + 2 + (arg ^ 0x80) - 0x80) & 0xFFFF)
            elif op == 0x82:
                go(bank << 16 | (a + 3 + arg) & 0xFFFF)
            elif op == 0x4C:
                go(bank << 16 | arg)
            elif op == 0x5C:
                go(arg)
            elif op in (0x20, 0x22):
                for mm, xx in self.exits(arg if op == 0x22 else bank << 16 | arg, m, x):
                    go(nxt, mm, xx)
            elif op in (0x7C, 0xFC) and arg < 0x10:
                # The routine's address comes out of the object X points at, so any handler can follow. The code
                # behind this call was written for one width only, so each handler must return with it.
                if op == 0x7C:
                    out.add((m, x))
                else:
                    go(nxt)
            elif op in (0x7C, 0xFC):
                if pc not in self.tables:
                    base = (bank & 0x3F) << 16 | arg
                    size = table_size(self.rom, bank << 16 | arg, (bank << 16 | arg) + 1024)
                    size = max(size, self.sizes.get(bank << 16 | arg, 0)) if self.rom[base:base + 2] == b"\0\0" else size
                    size = min(size, self.sizes.get(bank << 16 | arg, size))
                    self.tables[pc] = sorted({bank << 16 | self.rom[base + 2 * i] | self.rom[base + 2 * i + 1] << 8
                                              for i in range(size)})
                if not self.tables[pc]:
                    raise Unknown(f"no table at {pc:06X}")
                for t in self.tables[pc]:
                    if t & 0xFFFF < 0x10:                     # an empty entry
                        continue
                    if op == 0x7C:
                        go(t)
                    else:
                        for mm, xx in self.exits(t, m, x):
                            go(nxt, mm, xx)
            elif op == 0xDC and arg >= 0x8000:                # a pointer in ROM (bank 0)
                go(int.from_bytes(self.rom[arg:arg + 3], "little"))
            elif op in (0x6C, 0xDC):
                raise Unknown(f"pointer jump at {pc:06X}")
            elif op == 0xC2:
                go(nxt, m & ~(arg >> 5) & 1, x & ~(arg >> 4) & 1)
            elif op == 0xE2:
                go(nxt, m | arg >> 5 & 1, x | arg >> 4 & 1)
            elif op == 0x08:
                if len(saved) > 8:
                    raise Unknown("PHP in a loop")
                go(nxt, m, x, saved + ((m, x),))
            elif op == 0x28:
                if not saved:
                    raise Unknown(f"PLP of foreign flags at {pc:06X}")
                go(nxt, *saved[-1], saved[:-1])
            else:
                go(nxt)
        return out


def main():
    rom = Path(sys.argv[1]).read_bytes()
    nodes = json.loads(Path(sys.argv[2]).read_text())["nodes"]
    args = sys.argv[3:]
    ran, sizes = {}, {}
    if "--captures" in args:
        i = args.index("--captures")
        for path in args[i + 1:]:
            for c in json.loads(Path(path).read_text())["costs"]:
                if not c["emulation"]:
                    ran.setdefault(int(c["target_pc24"], 16), set()).add((int(c["entry_mx"][1]), int(c["entry_mx"][3])))
        del args[i:]
    if "--sizes" in args:
        sizes = {int(k, 16): v for k, v in json.loads(Path(args[args.index("--sizes") + 1]).read_text()).items()}
    tables, known, stay = {}, {}, set()
    for path in RECOMP.glob("bank*.cfg"):
        bank, text = int(path.stem[4:], 16), path.read_text(encoding="utf-8")
        for site, n, base in re.findall(r"^indirect_dispatch (\w{4}) (\d+) idx:X tables:(\w{4})", text, re.M):
            at = (bank & 0x3F) << 16 | int(base, 16)
            tables[bank << 16 | int(site, 16)] = sorted(
                {bank << 16 | rom[at + 2 * i] | rom[at + 2 * i + 1] << 8 for i in range(int(n))})
        for pc, *w in re.findall(r"^exit_mx_variant (\w{6}) (\d) (\d) (\d) (\d)", text, re.M):
            w = tuple(map(int, w))
            known[(int(pc, 16), w[0], w[1])] = w[2:]
        stay |= {int(pc, 16) for pc in re.findall(r"^force_lle (\w{6})", text, re.M)}
    wanted, sites = set(), {}
    for node in nodes.values():
        for why in node["reasons"]:
            m = re.match(r"unproven_call_at_(\w{6})_to_(\w{6})_m(\d)x(\d)", why)
            if m:
                key = (int(m[2], 16), int(m[3]), int(m[4]))
                wanted.add(key)
                sites.setdefault(key, set()).add(int(m[1], 16))
    prover, new, no = Prover(rom, tables, known, stay, sizes), {}, {}
    for key in sorted(wanted - known.keys()):
        if key[0] in stay:                  # it edits its caller's stack: that caller stays interpreted too
            no[key] = "kept interpreted (stack)"
            continue
        try:
            got = prover.exits(*key)
            if len(got) == 1:
                new[key] = next(iter(got))
            else:
                no[key] = f"exits {sorted(got)}"
        except Unknown as why:
            no[key] = str(why)
        if key in no:
            seen = set()
            for site in sites[key]:
                if key[1:] in ran.get(site, ()):
                    op = rom[(site >> 16 & 0x3F) << 16 | site & 0xFFFF]
                    seen |= ran.get(site + (4 if op == 0x22 else 3), set())
            if len(seen) == 1:
                new[key] = seen.pop()
                print(f"  {key[0]:06X} M{key[1]}X{key[2]}: returns M{new[key][0]}X{new[key][1]} in every run ({no.pop(key)})")
    sets = {}
    for key in list(no):
        if no[key].startswith("exits ["):
            sets[key] = sorted(prover.exits(*key))
            del no[key]
    lines = {}
    for path in RECOMP.glob("bank*.cfg"):                    # keep what earlier rounds proved
        text = path.read_text(encoding="utf-8")
        m = re.search(re.escape(BEGIN) + "\n(.*?)" + re.escape(END), text, re.S)
        if m:
            lines[int(path.stem[4:], 16)] = m[1].splitlines()
    for (pc, m, x), (em, ex) in new.items():
        lines.setdefault(pc >> 16, []).append(f"exit_mx_variant {pc:06x} {m} {x} {em} {ex}")
    for (pc, m, x), got in sets.items():
        rows = lines.setdefault(pc >> 16, [])
        rows.append(f"exit_mx_set {pc:06x} M{m}X{x} " + ",".join(f"M{a}X{b}" for a, b in got))
    for bank, rows in lines.items():
        path = RECOMP / f"bank{bank:02x}.cfg"
        text = path.read_text(encoding="utf-8")
        text = re.sub("\n*" + re.escape(BEGIN) + ".*?" + re.escape(END) + "\n", "\n", text, flags=re.S).rstrip("\n")
        path.write_text(text + "\n\n" + "\n".join([BEGIN, *sorted(set(rows)), END]) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(new)} exits proven, {len(sets)} with two possible widths, {len(no)} not")
    for (pc, m, x), why in no.items():
        print(f"  {pc:06X} M{m}X{x}: {why}")


if __name__ == "__main__":
    main()
