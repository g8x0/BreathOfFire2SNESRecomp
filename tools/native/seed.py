#!/usr/bin/env python3
"""Add the routines that played runs entered to recomp/symbols.toml, at the address the game runs them from.

    python tools/native/seed.py ROM CAPTURE.json [CAPTURE.json ...] [--dry-run]

CAPTURE.json comes from a run with SNESRECOMP_TIER2_CAPTURE=1. Takes the targets of calls, and of jumps through a
pointer table, that found no compiled entry. This replaces the toolkit's dyn_seed.py here: that one files HiROM
code under banks $40-$7D, while this game runs it at $C0-$FD, so the compiled copy would never be entered.
A wrong width or address is not a correctness risk: a compiled routine only runs when the CPU arrives at its exact
address and widths.
"""
import json
import re
import sys
from pathlib import Path

SYMBOLS = Path(__file__).resolve().parents[2] / "recomp" / "symbols.toml"
INDIRECT_JUMPS = {0x6C, 0x7C, 0xDC}


def offset(pc):
    bank, addr = pc >> 16, pc & 0xFFFF
    if bank in (0x7E, 0x7F) or ((bank & 0x7F) < 0x40 and addr < 0x8000):
        return None
    return (bank & 0x3F) << 16 | addr


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) < 2:
        sys.exit(__doc__)
    rom = Path(args[0]).read_bytes()
    text = SYMBOLS.read_text(encoding="utf-8")
    have = {(int(b) << 16) | int(a, 16)
            for a, b in re.findall(r'addr = "([0-9a-f]+)"\nbank = (\d+)', text)}
    found = {}
    for path in args[1:]:
        for d in json.loads(Path(path).read_text())["discoveries"]:
            if d.get("emulation") or not d.get("target_pc24"):
                continue
            pc, site = int(d["target_pc24"], 16), int(d["site_pc24"], 16)
            off, at = offset(pc), offset(site)
            if off is None or off >= len(rom) or rom[off] in (0x00, 0x02, 0x42, 0xDB, 0xFF):
                continue
            jump = d["site_kind"] == "goto_gap" and at is not None and rom[at] in INDIRECT_JUMPS
            if d["site_kind"] == "call_gap" or jump:
                found.setdefault(pc, {})
                found[pc][d["entry_mx"]] = found[pc].get(d["entry_mx"], 0) + d["observed_hits"]
    new = {pc: mx for pc, mx in sorted(found.items()) if pc not in have}
    print(f"{len(new)} new routines from {len(args) - 1} capture(s)")
    if "--dry-run" in sys.argv:
        return
    for pc, mx in new.items():
        best = max(mx, key=mx.get)
        text += (f'\n[[func]]\nname = "run_{pc:06X}"\naddr = "{pc & 0xFFFF:04x}"\nbank = {pc >> 16}\n'
                 f'entry_m = {best[1]}\nentry_x = {best[3]}\nemit = true\nnote = "tools/native/seed.py"\n')
    SYMBOLS.write_text(text, encoding="utf-8", newline="\n")


main()
