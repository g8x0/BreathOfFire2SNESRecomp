#!/usr/bin/env python3
"""Loading an older save-state slot keeps the newer statue save, on disk too (docs/CONTROLS.md).

usage: check_keep_saves.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --data EMPTY_DIR --state 7_save.sav [--port N]
"""
import argparse, re, subprocess, sys
from pathlib import Path

LUA = Path(__file__).resolve().parent / "lua"
ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
for o in ("exe", "rom", "data", "state"): ap.add_argument("--" + o, required=True)
ap.add_argument("--port", default="4660")
a = ap.parse_args()
p = subprocess.run([sys.executable, str(LUA / "luaroute.py"), "--exe", a.exe, "--rom", a.rom, "--data", a.data, "--state", a.state,
                    "--port", a.port, str(LUA / "check_keep_saves.lua")], capture_output=True, text=True, timeout=170)
print(p.stdout.strip())
want = re.search(r"KEEP (\d+)", p.stdout)
log = (Path(a.data) / "game.log").read_text(errors="replace")
srm = Path(a.data) / "saves" / "save.srm"
sram = srm.read_bytes() if srm.exists() else b""
at = sram.find(b"SAN!BOF2") - 2                              # a save is the block at $5000; the money is at $504A
have = int.from_bytes(sram[at + 0x4A:at + 0x4C], "little") if at >= 0 else None
ok = p.returncode == 0 and want and have == int(want[1]) and "in-game saves were kept" in log
print(f"{'PASS' if ok else 'FAIL'} the statue save is kept: {have} zenny on disk, {want and want[1]} wanted")
sys.exit(not ok)
