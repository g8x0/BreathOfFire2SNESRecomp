#!/usr/bin/env python3
"""Languages (docs/LANGUAGES.md): the right image, separate saves and save states, English untouched.

usage: check_lang.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --patches DIR [--work DIR]

DIR holds the player's own patch files (.ips, .bps; subfolders are fine). Starts the game hidden and silent for a few
hundred frames in each language that has a patch there, and once in Spanish without any patch. The route itself is
played with tools/route/lua (see tools/route/README.md).
"""
import argparse, hashlib, os, re, shutil, subprocess, tempfile
from pathlib import Path

CODES = {"es": 0, "en-ryusui": 1, "en-definitive": 1, "pt-BR": 1, "de": 1}   # 1: has its own code
FAILED = []


def check(what, ok, detail=""):
    print(("PASS " if ok else "FAIL ") + what + (f": {detail}" if detail and not ok else ""))
    if not ok: FAILED.append(what)


def run(a, data, frames=400, **env):
    cmd = [str(Path(a.exe).resolve()), "--no-launcher", "--rom", a.rom, "--data-dir", str(data), "--unpaced",
           "--exit-at-frame", str(frames)]
    e = {k: v for k, v in os.environ.items() if not k.startswith("BOF2_")}
    e.update(SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", **env)
    p = subprocess.run(cmd, env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=170,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    return p.returncode, p.stdout.decode("utf-8", "replace")


def setup(work, name, code, patches=()):
    data = work / name
    (data / "languages").mkdir(parents=True)
    for p in patches: shutil.copy(p, data / "languages")
    text = "[General]\nAutosave = 1\nRetroAchievements = 0\n[Sound]\nVoice = SOME_VOICE\n"
    if code: text += f"[Language]\nLanguage = {code}\n"
    (data / "config.ini").write_text(text)
    return data


def files(data): return sorted(str(p.relative_to(data)).replace("\\", "/") for p in (data / "saves").rglob("*") if p.is_file())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for o in ("--exe", "--rom", "--patches"): ap.add_argument(o, required=True)
    ap.add_argument("--work")
    a = ap.parse_args()
    patches = [p for p in Path(a.patches).rglob("*") if p.suffix.lower() in (".ips", ".bps")]
    work = Path(a.work or tempfile.mkdtemp(prefix="bof2lang"))
    rom_before = hashlib.sha256(Path(a.rom).read_bytes()).hexdigest()

    # English: no language line at all, and "en", with every patch lying there, run the same
    logs = []
    for name, code in (("en0", None), ("en1", "en")):
        data = setup(work, name, code, patches if code else ())
        rc, log = run(a, data, 900, BOF2_HASH_LOG=str(data / "hash.log"))
        logs.append((data / "hash.log").read_text() if (data / "hash.log").exists() else "")
        check(f"{name}: runs, all compiled code in use", rc == 0 and "excluded=0/" in log and "[lang]" not in log)
        check(f"{name}: saves stay in saves/", files(data) and all(f.count("/") == 1 for f in files(data)), files(data))
    check("English is the same with patches lying there", logs[0] != "" and logs[0] == logs[1])

    data = setup(work, "none", "es")
    rc, log = run(a, data)
    check("no patch: plays in English and says so", rc == 0 and "No patch for Spanish" in log and "excluded=0/" in log)
    check("no patch: uses the English saves", all(f.count("/") == 1 for f in files(data)), files(data))

    shared = setup(work, "shared", None, patches)
    for code, own in CODES.items():
        cfg = shared / "config.ini"
        t = re.sub(r"\n?\[Language\]\s*\nLanguage *=.*\n", "\n", cfg.read_text())
        cfg.write_text(t + f"\n[Language]\nLanguage = {code}\n")
        rc, log = run(a, shared, 700)
        if f"[lang] {code}," not in log:
            print(f"SKIP {code}: no patch for it in {a.patches}" if "No patch for" in log else log[-1500:])
            if "No patch for" not in log: FAILED.append(code)
            continue
        ex = int(re.search(r"main excluded=(\d+)/", log)[1])
        check(f"{code}: " + ("whole game interpreted" if own else "compiled code in use"), rc == 0 and (ex > 5000 if own else ex < 100), ex)
        got = [f for f in files(shared) if f.startswith(f"saves/{code}/")]
        check(f"{code}: its own save and save state", any(f.endswith(".srm") for f in got) and any(f.endswith(".sav") for f in got), got)
        check(f"{code}: achievements off, with the reason", "nly in the original English game" in log)
        kept = cfg.read_text()   # the game writes the file again when it ends
        check(f"{code}: the choice is still in config.ini", re.search(rf"^Language *= *{code}\s*$", kept, re.M) and "SOME_VOICE" in kept)
        m = re.search(r"menu rows (\d+) of (\d+)", log)
        check(f"{code}: all menu rows", m and m[1] == m[2])
        check(f"{code}: no hook armed on other code", "stays off" not in log)
        if own:   # its own check of the ROM, once at the first start, must not see what the options change in the data
            marks = {}
            for name, options in (("plain", ""), ("edits", "[Gameplay]\nDeEnemies = 1\nDeItems = 1\nUncapDamage = 1\n")):
                first = setup(work, f"first-{code}-{name}", code, patches)
                with open(first / "config.ini", "a") as f: f.write(options)
                rc, log = run(a, first, 2700)
                srm = next((first / "saves" / code).glob("*.srm"), None)
                marks[name] = srm.read_bytes() if rc == 0 and srm else None
            check(f"{code}: its first-start check passes with changed data", marks["plain"] and marks["plain"] == marks["edits"])
            if code != "en-definitive":   # those options are built into the hack and off there
                check(f"{code}: and the changes are made right after it", "[romedit]" in log and "applied" in log)
    check("English saves untouched by the others", not any(f.count("/") == 1 for f in files(shared)), files(shared))
    check("the ROM file is unchanged", hashlib.sha256(Path(a.rom).read_bytes()).hexdigest() == rom_before)
    if not a.work: shutil.rmtree(work, ignore_errors=True)
    print(f"{len(FAILED)} failed")
    raise SystemExit(bool(FAILED))


if __name__ == "__main__":
    main()
