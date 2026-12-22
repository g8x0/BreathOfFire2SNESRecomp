#!/usr/bin/env python3
"""Declare the pointer tables that played runs jumped through, so the routines behind them can be compiled.

    python tools/native/tables.py ROM CAPTURE.json [...] [--manifest src/gen/program_manifest.json] [--sizes F]

Finds every JMP (table,X) and JSR (table,X) the captures executed and writes one `indirect_dispatch` line per site
to recomp/bankNN.cfg, between the BEGIN/END marks. A table ends where the lowest routine it points to (above the
table) begins, at another known table, or at the first word that cannot be code. SIZES.json ({"C04EB3": 16}) gives
known sizes; a table is never made longer than both agree on. An index past the declared end still works: it runs
interpreted. --manifest adds the tables the last generation reported as unresolved: code no run has reached yet.
Repeat regeneration and this until it finds no more.
"""
import json
import re
import sys
from pathlib import Path

RECOMP = Path(__file__).resolve().parents[2] / "recomp"
BEGIN, END = "# >>> BEGIN pointer tables (tools/native/tables.py)", "# <<< END pointer tables"


def table_size(rom, table, limit):
    """Entries in the pointer table at this 24-bit address, which ends before `limit` at the latest."""
    bank, base = table & 0xFF0000, table & 0xFFFF
    at = lambda pc: (pc >> 16 & 0x3F) << 16 | pc & 0xFFFF
    n, low = 0, 0x10000
    while table + 2 * n < limit and base + 2 * n < low:
        t = rom[at(table) + 2 * n] | rom[at(table) + 2 * n + 1] << 8
        if t < 0x10 or rom[at(bank | t)] in (0x00, 0x02, 0x42, 0xDB, 0xFF):
            break
        if t > base:
            low = min(low, t)
        n += 1
    return n


def main():
    args = [a for a in sys.argv[1:]]
    sizes = {}
    if "--sizes" in args:
        i = args.index("--sizes")
        sizes = {int(k, 16): v for k, v in json.loads(Path(args[i + 1]).read_text()).items()}
        del args[i:i + 2]
    manifest = None
    if "--manifest" in args:
        i = args.index("--manifest")
        manifest = json.loads(Path(args[i + 1]).read_text())
        del args[i:i + 2]
    rom = Path(args[0]).read_bytes()
    off = lambda pc: (pc >> 16 & 0x3F) << 16 | pc & 0xFFFF
    sites = {}
    for path in args[1:]:
        for c in json.loads(Path(path).read_text())["costs"]:
            pc = int(c["target_pc24"], 16)
            if pc >> 16 in (0x7E, 0x7F) or off(pc) >= len(rom):
                continue
            if rom[off(pc)] in (0x7C, 0xFC):
                sites[pc if pc >> 16 >= 0xC0 else pc | 0xC00000] = 0
    for node in (manifest["nodes"].values() if manifest else ()):
        for d in node["demands"]:
            pc = d["site_pc24"]
            if d["resolution"] == "lle_dynamic" and pc >> 16 >= 0xC0 and rom[off(pc)] in (0x7C, 0xFC):
                sites[pc] = 0
    for path in RECOMP.glob("bank*.cfg"):               # keep what earlier captures found
        bank = int(path.stem[4:], 16)
        for m in re.finditer(r"^indirect_dispatch (\w{4}) ", path.read_text(encoding="utf-8"), re.M):
            sites[bank << 16 | int(m[1], 16)] = 0
    base = {pc: rom[off(pc) + 1] | rom[off(pc) + 2] << 8 for pc in sites}
    # JSR ($0001,X) and the like: X points at an object that holds the routine's address, so there is no table.
    sites = {pc: 0 for pc in sites if base[pc] >= 0x10}
    base = {pc: base[pc] for pc in sites}
    starts = sorted({pc & 0xFF0000 | b for pc, b in base.items()})
    out, short = {}, 0
    for pc in sorted(sites):
        table = pc & 0xFF0000 | base[pc]
        limit = min([t for t in starts if t > table] + [table + 1024])
        n = table_size(rom, table, limit)
        if table in sizes and sizes[table] != n:
            short += 1
            n = min(n, sizes[table])
        if n:
            out.setdefault(pc >> 16, []).append(f"indirect_dispatch {pc & 0xFFFF:04x} {n} idx:X tables:{base[pc]:04x}")
    for bank, lines in out.items():
        path = RECOMP / f"bank{bank:02x}.cfg"
        text = path.read_text(encoding="utf-8") if path.exists() else f"bank = {bank:02x}\n"
        text = re.sub(re.escape(BEGIN) + ".*?" + re.escape(END) + "\n", "", text, flags=re.S).rstrip("\n")
        path.write_text(text + "\n\n" + "\n".join([BEGIN, *lines, END]) + "\n", encoding="utf-8", newline="\n")
    print(f"{sum(map(len, out.values()))} tables in {len(out)} banks; {short} cut to the known size")


if __name__ == "__main__":
    main()
