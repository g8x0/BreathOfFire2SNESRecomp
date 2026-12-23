#!/usr/bin/env python3
"""Write docs/SETTINGS.md: every row of the Companion, from its own table (launcher/NativeConfig.cs, `Fields`).

usage: python tools/settings_doc.py [--check]      --check: fail if the file is not up to date
"""
import re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC, OUT = ROOT / "launcher/NativeConfig.cs", ROOT / "docs/SETTINGS.md"
STR = r'"((?:[^"\\]|\\.)*)"'
PAGES = ["Game", "Gameplay", "Battles and menus", "Field Guide", "Definitive", "Stats and timer", "Comfort", "Widescreen", "Display",
         "Filters", "GBA version", "Performance", "Audio", "Music", "Reading", "Language", "Input", "Hotkeys", "RetroAchievements"]
TIMES = [(str(n), f"{n + 1}x") for n in range(8)] + [("8", "16x")]
PERCENT = [(str(n), f"{100 - 10 * n}%") for n in range(10)]
SHADERS = ("CRT Soft, LCD Grid, HQ2x, HQ3x, HQ4x, xBRZ, Sharp, Warm Composite, and RetroArch's CRT-Royale, crt-guest-advanced, crt-geom, "
           "crt-easymode, ScaleFX and Blargg NTSC")


def rows():
    text = SRC.read_text(encoding="utf-8")
    text = text[text.index("Field[] Fields ="):]
    text = text[:text.index("\n    };")]
    un = lambda s: s.replace('\\"', '"').replace("\\\\", "\\")
    for m in re.finditer(r"^        (Bool|Choice|Int|Hotkey|new)\((.*?)(?=^        (?:Bool|Choice|Int|Hotkey|new)\(|\Z)", text, re.M | re.S):
        kind, body = m[1], re.sub(r"^\s*//.*$", "", m[2], flags=re.M)
        s = [un(x) for x in re.findall(STR, body)]
        if kind == "Hotkey":
            key = re.match(rf'{STR}, {STR}, {STR}, (KeyNames\.None|{STR})', body)
            yield "Hotkeys", s[1], "none" if key[4] == "KeyNames.None" else un(key[5]), "", s[-1]
        elif kind == "Bool":
            on = re.search(rf"{STR}, (true|false),", body)[2] == "true"
            yield s[-5], s[-4], "On" if on else "Off", "Off, On", s[-1]
        elif kind == "Int":
            v = re.search(r'", (\d+), (\d+), (\d+),', body)
            yield s[1], s[2], v[1], f"{v[2]} to {v[3]}", s[5]
        elif kind == "Choice":
            head = re.match(rf'(\w+|{STR}), (\w+|{STR}), {STR}, {STR}, {STR}, ([\w.]+|{STR}),\s*{STR}', body)
            page = un(head[4]) if head[4] is not None else "GBA version"
            default = un(head[9]) if head[9] is not None else ""
            opts = [(un(a), un(b)) for a, b in re.findall(rf"\({STR}, {STR}\)", body[head.end():])]
            if not opts:
                opts = TIMES if "Times" in body[head.end():] else PERCENT if "Range(0, 10)" in body[head.end():] else []
            if s[-1] and "Translations.All" in body:
                opts = [("", "English"), ("es", "Spanish"), ("pt-BR", "Portuguese (Brazil)"), ("de", "German"), ("en-ryusui", "English (Ryusui's translation)"), ("en-definitive", "English (Definitive Edition)")]
            if "PalettePacks.Off" in body:
                opts = [("", "Off"), ("+", "the packs you added")]
            names = dict(opts)
            yield page, un(head[5]) + (" (Android)" if "ScreenLookId" in body else ""), names.get(default, opts[0][1] if opts else default), ", ".join(b for _, b in opts), un(head[10])
        elif "GbaRomId" in body or "PatchId" in body:
            yield "GBA version", s[2], "none", "a file", s[-1]
        elif "ShaderPath" in body:
            yield "Filters", "Shader", "None", "None, or any of the shaders below", "A look for the picture, such as an old TV or smoother pixel art. Needs the Automatic or OpenGL renderer."
        elif "WindowSizeId" in body:
            yield "Display", s[3], "Auto", "Auto, or width x height", s[-1]
        elif "read.voice" in body:
            yield "Reading", "Voice", "the Windows default", "the voices installed in Windows", s[-1]
        else:
            raise SystemExit("cannot read: " + body[:160])


def main():
    pages = {}
    n = 0
    for page, *row in rows():
        pages.setdefault(page, []).append(row); n += 1
    extra = [p for p in pages if p not in PAGES]
    if extra:
        raise SystemExit(f"new pages, add them to PAGES: {extra}")
    out = ["# Every setting", "",
           f"All {n} settings of the Breath of Fire II Companion, page by page, with what they are set to on a fresh install. Nearly all of them are also in",
           "the in-game menu (**Esc**, or **Select+L** on a controller), under the same names. You never have to edit a file.", "",
           "The randomizer and Archipelago have pages of their own: [RANDOMIZER.md](RANDOMIZER.md), [ARCHIPELAGO.md](ARCHIPELAGO.md).",
           "What a page's features do in detail is in the other documents of this folder.", "",
           "<!-- Written by tools/settings_doc.py from launcher/NativeConfig.cs. Change the text there. -->", "",
           "**Pages:** " + " · ".join(f"[{p}](#{p.lower().replace(' ', '-')})" for p in PAGES if p in pages), ""]
    for p in PAGES:
        if p not in pages: continue
        out += [f"## {p}", ""]
        esc = lambda s: s.replace("|", "\\|")
        if p == "Hotkeys":
            out += ["| Action | Key | What it does |", "|---|---|---|"] + [f"| **{esc(a)}** | {esc(d)} | {esc(h)} |" for a, d, _, h in pages[p]]
            out += [f"| **Save slot 1 to 4** | Shift+F1 to Shift+F4 | Saves the moment into that slot. |", f"| **Load slot 1 to 4** | F1 to F4 | Loads that slot. |"]
        else:
            out += ["| Setting | Starts as | Choices | What it does |", "|---|---|---|---|"] + [f"| **{esc(a)}** | {esc(d)} | {esc(c)} | {esc(h)} |" for a, d, c, h in pages[p]]
        if p == "Filters":
            out += ["", "Shaders that come with the game: " + SHADERS + "."]
        out.append("")
    text = "\n".join(out)
    if "--check" in sys.argv:
        if OUT.read_text(encoding="utf-8") != text: raise SystemExit("docs/SETTINGS.md is not up to date: run tools/settings_doc.py")
        print("PASS", n, "settings"); return
    OUT.write_text(text, encoding="utf-8", newline="\n"); print("wrote", OUT, n, "settings")


main()
