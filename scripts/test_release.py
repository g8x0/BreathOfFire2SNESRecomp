"""test_release.py ZIP --rom ROM [--statue STATE] [--companion DIR] [--keep]

Test a finished release zip the way a player gets it: unzipped into an empty folder whose path has spaces, with a PATH
that holds Windows and nothing else. Hidden and silent. Checks:

  files      check_release.py on the unzipped folder, and the .sha256
  first run  the exe starts, writes its settings beside itself, takes the ROM and reaches the title
  data       with --data-dir, as RecompLauncher starts it (its own arguments from recomplauncher.json), nothing in the
             game folder changes: every file is compared
  states     a save state made in one process gives the same memory in the next, 100 frames long
  saving     with --statue, a save state in front of a Dragon God statue: the save is on disk while the game still
             runs, survives a killed process, and loads from the file menu. Make the state with tools/playtest/lab.py
             --state <a state in HomeTown> --lua scripts/statue.lua --save statue
  launcher   every page is drawn from the unzipped copy; launcher/tests against its exe; RecompLauncher file check
  update     the launcher's own updater, from a made-up 0.0.9 with settings, sign-in and saves, to this zip

What was not run is listed as skipped. Needs: python, the .NET 8 SDK.
"""
import argparse
import csv
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_release  # noqa: E402

ROOT = check_release.ROOT
GAME, COMPANION = check_release.GAME, check_release.COMPANION + ".exe"
TITLE = "until16 0D96 == 26C 3000\nuntil16 0C99 == 26C 3000\nwait 60\n"   # the title: scene and map 26C
HIDDEN = getattr(subprocess, "CREATE_NO_WINDOW", 0)
passed, skipped = [], []


def check(ok, name, detail=""):
    if not ok: raise SystemExit(f"FAIL {name} {detail}")
    passed.append(name)
    print("ok  ", name)


def environment():
    """A player's PC: Windows itself, no compilers, no build folders."""
    keep = ("SYSTEMROOT", "WINDIR", "SYSTEMDRIVE", "TEMP", "TMP", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "PROGRAMDATA",
            "PROGRAMFILES", "PROGRAMFILES(X86)", "PROGRAMW6432", "COMSPEC", "PROCESSOR_ARCHITECTURE", "NUMBER_OF_PROCESSORS")
    env = {k: v for k, v in os.environ.items() if k.upper() in keep}
    root = os.environ.get("SYSTEMROOT", r"C:\Windows")
    env.update(PATH=root + r"\System32;" + root, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
               SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001")
    return env


def play(folder, script, *args, work, trace=None, kill_when=None):
    """One run of the game. Returns its log. kill_when(): end the process at once when it says so."""
    run = work / f"run{len(list(work.glob('run*.txt')))}"
    Path(f"{run}.txt").write_text(script + "quit\n")
    env = environment()
    if trace: env["SNESRECOMP_STATE_TRACE"] = str(trace)
    with open(f"{run}.log", "w") as log:
        p = subprocess.Popen([str(folder / GAME), *map(str, args), "--unpaced", "--script", f"{run}.txt"], cwd=folder, env=env,
                             stdout=log, stderr=subprocess.STDOUT, creationflags=HIDDEN)
        try:
            if kill_when:
                end = time.monotonic() + 60
                while p.poll() is None and time.monotonic() < end and not kill_when(): time.sleep(0.005)
                if p.poll() is not None: raise SystemExit(f"FAIL the game closed before the save was on disk: {run}.log")
            else: p.wait(90)
        finally:
            if p.poll() is None: p.kill(); p.wait()
    text = Path(f"{run}.log").read_text(errors="replace")
    if not kill_when:
        if p.returncode: raise SystemExit(f"FAIL exit code {p.returncode}: {run}.log")
        if '"dispatch_misses":0' not in text or "timeout" in text.lower(): raise SystemExit(f"FAIL see {run}.log")
    return text


def files(folder):
    return {p.relative_to(folder).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in folder.rglob("*") if p.is_file()}


def crcs(trace):
    with open(trace) as f: return [row[1] for row in csv.reader(f)]


def dotnet(*args, env=None):
    r = subprocess.run(["dotnet", "run", "-c", "Release", "--", *map(str, args)], cwd=ROOT / "launcher/tests", capture_output=True,
                       text=True, env=env, timeout=300, creationflags=HIDDEN)
    if r.returncode: raise SystemExit("FAIL launcher/tests: " + (r.stdout + r.stderr)[-1500:])
    return r.stdout.strip().splitlines()[-1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("zip", type=Path)
    ap.add_argument("--rom", required=True, type=Path)
    ap.add_argument("--statue", type=Path)
    ap.add_argument("--companion", type=Path, default=ROOT.parent / "CompanionLauncher", help="Companion Launcher checkout")
    ap.add_argument("--keep", action="store_true", help="leave the test folder")
    a = ap.parse_args()
    a.zip, a.rom = a.zip.resolve(), a.rom.resolve()
    with tempfile.TemporaryDirectory(prefix="Breath of Fire II test ", delete=not a.keep) as t:
        run(a, Path(t))
        if a.keep: print("kept", t)
    print(f"PASS {len(passed)} checks" + (f"; skipped: {', '.join(skipped)}" if skipped else ""))


def run(a, top):
    work = top / "work"
    work.mkdir()
    said = Path(str(a.zip) + ".sha256").read_text().split()[0]
    check(hashlib.sha256(a.zip.read_bytes()).hexdigest() == said, "the .sha256 file matches the zip")

    def unzip(where):
        with zipfile.ZipFile(a.zip) as z:
            tops = {n.split("/")[0] for n in z.namelist()}
            if tops != {a.zip.stem}: raise SystemExit(f"FAIL one folder expected in the zip: {tops}")
            z.extractall(where)
        return where / a.zip.stem

    game = unzip(top / "My Games")
    found = list(check_release.problems(game))
    check(not found, "release folder complete and clean", "; ".join(found))

    # ---- first run, everything beside the exe
    play(game, TITLE + "key b 3\nwait 20\nkey n 3\nwait 20\nkey , 3\nwait 20\n", "--no-launcher", "--rom", a.rom, work=work)
    check((game / "config.ini").is_file() and (game / "keybinds.ini").is_file(), "starts with Windows alone on PATH and reaches the title")
    check(not (game / "diagnostics").exists() and not list(game.rglob("mark-*")), "the playtest keys do nothing and leave nothing in a player's copy")

    # ---- as RecompLauncher starts it: nothing may change in the game folder
    clean = unzip(top / "Install folder")
    manifest = json.loads((clean / "recomplauncher.json").read_text(encoding="utf-8"))
    data = top / "Player data"
    args = [w.replace("{data}", str(data)).replace("{input:game}", str(a.rom)) for w in manifest["start"]["args"]]
    before = files(clean)
    for p in clean.rglob("*"):
        if p.is_file(): p.chmod(0o444)
    trace = [work / "a.csv", work / "b.csv"]
    play(clean, TITLE + "savestate 2\nwait 120\n", *args, work=work, trace=trace[0])
    play(clean, "wait 30\nloadstate 2\nwait 120\n", *args, work=work, trace=trace[1])
    one, two = crcs(trace[0])[-115:-10], crcs(trace[1])[-115:-10]
    check(one == two and len(set(one)) > 50, "a save state gives the same memory in a new process")
    check(files(clean) == before, "with --data-dir nothing in the game folder changes")
    check({"config.ini", "saves/save2.sav"} <= set(files(data)), "settings and saves are in the data folder")
    checker = a.companion / "scripts/check_recomplauncher.py"
    if checker.is_file():
        for extra in ([str(clean / "recomplauncher.json")], ["--archive", str(a.zip)]):
            r = subprocess.run([sys.executable, "-I", str(checker), *extra], capture_output=True, text=True)
            check(r.returncode == 0, "check_recomplauncher.py " + extra[0].split(os.sep)[-1], r.stdout + r.stderr)
    else: skipped.append("check_recomplauncher.py (no Companion Launcher checkout)")

    # ---- a statue save, and a process that is killed
    if a.statue:
        srm = data / "saves/save.srm"
        start = srm.read_bytes() if srm.exists() else b""
        state = ["--load-state", a.statue.resolve()]
        def saved():
            try: return srm.stat().st_size == 0x2000 and srm.read_bytes() != start
            except OSError: return False   # not there yet, or the game is putting it in place right now
        play(clean, "press a 3\nwait 40\n" * 60 + "wait 100000\n", *args, *state, work=work, kill_when=saved)
        check(b"SAN!BOF2" in srm.read_bytes(), "a statue save is on disk while the game runs, and survives a killed process")
        play(clean, TITLE + "press start 4\nwait 60\n" * 4 + "until 1D69 != 0 300\n" + "press a 4\nwait 60\n" * 6
             + "until16 0C99 == 2 1500\nwait 60\n", *args, work=work)
        check(True, "the save loads from the file menu in a new process")
    else: skipped.append("statue save (--statue)")

    # ---- launcher
    pages = top / "pages"
    env = environment()
    if os.environ.get("DOTNET_ROOT"): env["DOTNET_ROOT"] = os.environ["DOTNET_ROOT"]
    r = subprocess.run([str(game / COMPANION), "--game", str(game), "--smoke-test", str(pages)], env=env, timeout=120, creationflags=HIDDEN)
    check(r.returncode == 0 and len(list(pages.glob("*.png"))) >= 10, "the launcher draws its pages from the unzipped copy")
    result = dotnet(env=dict(os.environ, BOF2_ROM=str(a.rom), BOF2_EXE=str(game / GAME), SDL_AUDIODRIVER="dummy"))
    check('"passed":true' in result, "launcher tests against the unzipped exe", result)
    skipped.extend(json.loads(result)["skipped"])     # what they need is in the environment: BOF2_GBA_ROM, BOF2_PATCHES, ...

    # ---- update from an older version
    version = (ROOT / "VERSION").read_text().strip()
    old = unzip(top / "Updating").rename(top / "Updating" / "v0.0.9")
    mine = {"config.ini": b"[General]\nAutosave = 1\n# mine\n", "keybinds.ini": b"[player1]\na = Q\n", "retroachievements.token": b"nobody\nmade-up\n",
            "rom.cfg": str(a.rom).encode(), "saves/save.srm": b"\x01" * 0x2000, "saves/save3.sav": b"state", "diagnostics/on.txt": b"on"}
    (old / "saves").mkdir()
    (old / "diagnostics").mkdir()   # a playtester's own: an update must not turn the marking keys off
    for name, content in mine.items(): (old / name).write_bytes(content)
    (old / GAME).write_bytes(b"old game")
    new = Path(dotnet("update", a.zip, old, "0.0.9", version, top / "launcher data"))
    check(all((new / n).read_bytes() == c for n, c in mine.items()), "an update from 0.0.9 keeps settings, sign-in and saves")
    check(subprocess.run([str(new / GAME), "--version"], capture_output=True, text=True).stdout.strip().endswith(version), "and brings the new game")


if __name__ == "__main__":
    main()
