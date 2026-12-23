#!/usr/bin/env python3
"""Puts a release into a playtester's own copy of the game, with the marking keys on.

usage: update_copy.py ZIP FOLDER [--rom ROM] [--shortcut FILE.lnk]

Files of the release are replaced; everything else in FOLDER (settings, saves, marks, the sign-in) is left alone. The
exe before this one is kept as a .bak. Nothing happens while the game or the Companion is open. FOLDER may be new.
"""
import argparse, hashlib, shutil, subprocess, sys, zipfile
from pathlib import Path, PurePosixPath

GAME, COMPANION, LIST = "BreathOfFire2SNESRecomp.exe", "Breath of Fire II Companion.exe", "diagnostics/files-of-the-release.txt"
MINE = {"config.ini", "keybinds.ini", "input.ini", "rom.cfg", "retroachievements.token"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("zip", type=Path)
    ap.add_argument("folder", type=Path)
    ap.add_argument("--rom", type=Path, help="for a new copy: the ROM the Companion suggests")
    ap.add_argument("--shortcut", type=Path)
    a = ap.parse_args()
    folder = a.folder.resolve()
    if folder.exists() and any(folder.iterdir()) and not (folder / GAME).exists(): raise SystemExit(f"FAIL {folder} holds something else")
    for f in [folder / GAME, *folder.glob("*.dll"), folder / COMPANION]:
        try:
            if f.exists(): f.open("r+b").close()
        except PermissionError: raise SystemExit("FAIL the game or the Companion is open; nothing was changed")
    with zipfile.ZipFile(a.zip) as z:
        new = {str(PurePosixPath(*PurePosixPath(n).parts[1:])): n for n in z.namelist() if not n.endswith("/")}
        clash = [n for n in new if n in MINE or n.split("/")[0] in ("saves", "diagnostics")]
        if clash: raise SystemExit(f"FAIL the zip would overwrite {clash}")
        (folder / "diagnostics").mkdir(parents=True, exist_ok=True)
        if (folder / GAME).exists(): shutil.copy2(folder / GAME, folder / (GAME + ".bak"))
        for name, inside in new.items():
            data, to = z.read(inside), folder / name
            to.parent.mkdir(parents=True, exist_ok=True)
            to.write_bytes(data)
            if hashlib.sha256(to.read_bytes()).digest() != hashlib.sha256(data).digest(): raise SystemExit(f"FAIL {name} was not written")
    before = (folder / LIST).read_text().splitlines() if (folder / LIST).exists() else []
    for name in set(before) - set(new): (folder / name).unlink(missing_ok=True)   # only what an earlier release brought
    (folder / LIST).write_text("\n".join(sorted(new)) + "\n")
    (folder / "diagnostics" / "on.txt").write_text("The marking keys are on while this file is here: B mark, N note, comma copy.\n")
    if a.rom and not (folder / "rom.cfg").exists(): (folder / "rom.cfg").write_text(str(a.rom.resolve()))
    if a.shortcut:
        q = lambda p: "'" + str(p).replace("'", "''") + "'"
        subprocess.run(["powershell.exe", "-NoProfile", "-Command", f"$s = (New-Object -ComObject WScript.Shell).CreateShortcut({q(a.shortcut.resolve())}); "
                        f"$s.TargetPath = {q(folder / COMPANION)}; $s.WorkingDirectory = {q(folder)}; $s.IconLocation = {q(str(folder / COMPANION) + ',0')}; $s.Save()"], check=True)
    print(subprocess.run([str(folder / GAME), "--version"], capture_output=True, text=True).stdout.strip(), "in", folder)


if __name__ == "__main__":
    sys.exit(main())
