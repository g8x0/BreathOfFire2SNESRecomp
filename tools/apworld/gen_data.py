"""Writes tools/apworld/bof2/data.py: every place with the item the original has there, so that Archipelago needs no ROM.

    python tools/apworld/gen_data.py <Breath of Fire II (USA) ROM>          write it
    python tools/apworld/gen_data.py <ROM> --check                          only say whether it is up to date

Names, story stages and what can be missed come from src/bof2_locations.inc, the list the game itself is built with.
Of the ROM only item numbers and item names are taken."""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tools/apworld/bof2/data.py"
BASE = 0x0B2F0000
KEY_ITEM = 0x100
KINDS = {"CHEST": 0, "HIDDEN": 1, "SUNKEN": 2, "KEY": 3}
KEYS = {0x03: "D-R-Key", 0x09: "Royal Ring", 0x0C: "Whale Bell", 0x12: "Evidence", 0x0F: "Evrai Rx"}
CHESTS, DRESSERS, ITEMS, MONEY = 0x63D3A, 0x5B500, 0x70000, 0x1A0E0
MAPS = 0x201
LOC = re.compile(r'^LOC\((\w+), (\d+), "((?:[^"\\]|\\.)*)", "((?:[^"\\]|\\.)*)", (\d), (\d), (\d)\)', re.M)


def item_name(rom: bytes, i: int) -> str:
    if 0x53 <= i <= 0x56:
        at = MONEY + 2 * (i - 0x53)
        return f"{int.from_bytes(rom[at:at + 2], 'little')} Zenny"
    raw = rom[ITEMS + 16 * i:ITEMS + 16 * i + 8]
    return "".join(chr(c) for c in raw if 0x20 <= c < 0x7F).strip().replace("<", "'")   # the font's apostrophe


def dresser_items(rom: bytes) -> dict[int, int]:
    out: dict[int, int] = {}
    for m in range(MAPS):
        p = int.from_bytes(rom[DRESSERS + 2 * m:DRESSERS + 2 * m + 2], "little")
        for k in range(rom[DRESSERS + p] if p else 0):
            r = DRESSERS + p + 1 + 4 * k
            out.setdefault(rom[r + 3], rom[r + 2])
    return out


def build(rom: bytes) -> str:
    hidden = dresser_items(rom)
    rows, names = [], {}
    for kind, number, place, spot, story, fixed, missable in LOC.findall((ROOT / "src/bof2_locations.inc").read_text(encoding="utf-8")):
        if fixed == "1":
            continue
        k, n = KINDS[kind], int(number)
        item = KEY_ITEM + n if k == 3 else hidden[n] if k == 1 else rom[CHESTS + n]
        names[item] = KEYS[n] if k == 3 else item_name(rom, item)
        rows.append((BASE + (k << 12) + n, f"{place} - {spot}", int(story), missable == "1", item))
    rows.sort()
    if len({r[1] for r in rows}) != len(rows) or len(set(names.values())) != len(names):
        raise SystemExit("two places or two items share a name")
    body = ['"""Made by tools/apworld/gen_data.py from the game\'s own tables. Do not edit."""', "",
            "# item number: name", "ITEMS: dict[int, str] = {"]
    body += [f"    0x{i:03X}: {names[i]!r}," for i in sorted(names)]
    body += ["}", "", "# id, name, story stage, can be missed, the item the original has there",
             "LOCATIONS: list[tuple[int, str, int, bool, int]] = ["]
    body += [f"    (0x{r[0]:08X}, {r[1]!r}, {r[2]}, {r[3]}, 0x{r[4]:03X})," for r in rows]
    return "\n".join(body + ["]", ""])


def main() -> None:
    text = build(Path(sys.argv[1]).read_bytes())
    if "--check" in sys.argv:
        if OUT.read_text(encoding="utf-8") != text:
            raise SystemExit("data.py is out of date: run gen_data.py")
        print("data.py is up to date")
        return
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"{OUT}: {text.count('(0x0B2F')} places")


if __name__ == "__main__":
    main()
