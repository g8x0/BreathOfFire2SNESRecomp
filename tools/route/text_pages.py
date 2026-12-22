#!/usr/bin/env python3
"""Compare the pages text_pages.lua saved: every speed must show the same white letters as the original speed.

usage: text_pages.py DIR
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image


def letters(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(int)
    return a[136:206].min(axis=2) >= 240   # the box; what shows through a clear box is darker


bad = pages = 0
for base in sorted(Path(sys.argv[1]).glob("*_00.bmp")):
    want = letters(base)
    for speed in (1, 2):
        other = Path(str(base).replace("_00.bmp", f"_{speed:02d}.bmp"))
        off = int((letters(other) != want).sum()) if other.exists() else -1
        pages += 1
        bad += off != 0
        if off: print(f"{other.name}: {off} letter pixels differ" if off > 0 else f"{other.name}: missing")
print(f"{pages} pages compared, {bad} differ")
sys.exit(bad > 0 or pages == 0)
