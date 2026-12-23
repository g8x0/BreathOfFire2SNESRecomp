#!/usr/bin/env python3
"""The robot player: plays Breath of Fire II's story by itself, hidden, silent and fast, and reports what looks wrong.

usage: robot.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --work DIR [--setup original] [--start new|SAVE.srm|STATE.sav]
                [--port 4600] [--album] [--minutes 20] story.lua ...

WORK holds the player's own data and stays outside the repo. Setups are below; tools/robot/README.md has the rest.
"""
import argparse, glob, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT / "snesrecomp" / "tools"), str(ROOT / "tools" / "route" / "lua")]
from luaroute import connect  # noqa: E402

DE = "DeEnemies DeItems DeSpells DeLearn DeStart DeLevels DeDrops DeShops DeWisdom DeStatus DeElements DeGear DeSkills DeFusion DeSmoke DeWarp DeBoombada DeNames DeEnding UncapDamage UncapStats".split()
QOL = ("TextSpeed=2,Run=2,BattleSpeed=2,ReduceFlashing=1,WaveEffects=0,SmoothBattles=1,FixCrashes=1,FixAgilityUp=1,FixShamanLuck=1,"
       "FixKuwadora=1,FixBabaruku=1,FixEnemyMagic=1,Stats=1,Timer=2,Mouse=1,SmoothMotion=1,EnemyHp=2,ShopCompare=1,ShopOwned=1,"
       "ClearNotes=1,SortBag=1,FieldGuide=1,MissableNotices=1,GuideWindow=1")
OWN = "BattleSpeed=2,Stats=1,Timer=2,SmoothMotion=1,EnemyHp=2,SortBag=1,FieldGuide=1,MissableNotices=1,GuideWindow=1,TextSpeed=2,ReduceFlashing=1,WaveEffects=0,SmoothBattles=1,FixCrashes=1,FixKuwadora=1,FixBabaruku=1,FixEnemyMagic=1"
SETUPS = {   # environment of the test build
    "original": {"BOF2_OPTIONS": "TextSpeed=2", "BOF2_WS": "0"},
    "everything": {"BOF2_OPTIONS": QOL, "BOF2_WS": "32:9"},
    "wide": {"BOF2_OPTIONS": "TextSpeed=2", "BOF2_WS": "16:9"},
    "rules": {"BOF2_OPTIONS": "TextSpeed=2,SharedExp=2,PartyChange=1," + ",".join(k + "=1" for k in DE), "BOF2_WS": "16:9"},
    "randomizer": {"BOF2_OPTIONS": "TextSpeed=2", "BOF2_WS": "16:9", "BOF2_RANDO": "Enabled=on,Seed=ROBOT,Shops=on,Drops=on"},
    "ryusui": {"BOF2_LANG": "en-ryusui", "BOF2_OPTIONS": OWN, "BOF2_WS": "16:9"},
    "ryusui-plain": {"BOF2_LANG": "en-ryusui", "BOF2_OPTIONS": "", "BOF2_WS": "0"},   # the patch alone, to see whose a fault is
    "definitive": {"BOF2_LANG": "en-definitive", "BOF2_OPTIONS": OWN, "BOF2_WS": "16:9"},
    "spanish": {"BOF2_LANG": "es", "BOF2_OPTIONS": QOL, "BOF2_WS": "16:9"},
    "portuguese": {"BOF2_LANG": "pt-BR", "BOF2_OPTIONS": OWN, "BOF2_WS": "16:9"},
    "german": {"BOF2_LANG": "de", "BOF2_OPTIONS": OWN, "BOF2_WS": "16:9"},
    "gba": {"BOF2_OPTIONS": "TextSpeed=2,Portraits=1,BattleUi=1", "BOF2_WS": "16:9"},
}
OWN_CODE = {"en-ryusui", "en-definitive", "pt-BR", "de"}
SHOW = re.compile(r"^(GOAL|LESSON|BUG|BOSS|STORY|STRONGER|FAIL|PASS|SAY|  (last|before):)")


def convert(data):
    """A battery save of the original for a translation with its own code: another signature, and the sum of the 16-bit words of each slot."""
    d = bytearray(data)
    for s in range(0, len(d), 0x800):
        if d[s:s + 0x800].find(b"SAN!BOF2") >= 0:
            d[s:s + 0x800] = d[s:s + 0x800].replace(b"SAN!BOF2", b"D4S!BOF2")
            d[s:s + 2] = (sum(int.from_bytes(d[i:i + 2], "little") for i in range(s + 2, s + 0x800, 2)) & 0xFFFF).to_bytes(2, "little")
    return bytes(d)


def slim(text):
    """A script without comments and indents (the lines stay, for error messages): the bridge takes 64 KB at once."""
    return "\n".join("" if s.startswith("--") else re.sub(r"\s+-- [^\"']*$", "", s) for s in (line.strip() for line in text.splitlines()))


def lua(v):
    return str(v) if isinstance(v, (int, float)) else json.dumps(v)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe"); ap.add_argument("--rom"); ap.add_argument("--work", required=True, type=Path)
    ap.add_argument("--setup", default="original", choices=SETUPS); ap.add_argument("--start", default="new")
    ap.add_argument("--patches", type=Path, help="folder with the tester's own translation patches")
    ap.add_argument("--gba", help="the tester's own GBA ROM, for the gba setup")
    ap.add_argument("--port", type=int, default=4600); ap.add_argument("--minutes", type=float, default=20)
    ap.add_argument("--width", help="another width for this setup: 0 (as on the SNES), 16:9, 21:9, 32:9")
    ap.add_argument("--album", action="store_true"); ap.add_argument("--all", action="store_true", help="show every line")
    ap.add_argument("--survey", help="n/of: load every map and write the road atlas to WORK; run it once, in parts at the same time")
    ap.add_argument("--live", action="store_true", help="stay open and take orders"); ap.add_argument("--ask", help="give an order to the run of this name")
    ap.add_argument("--order", type=float, default=90, help="seconds an order may take")
    ap.add_argument("--fast", action="store_true", help="with cheats: no random battles, a strong party; to learn the way")
    ap.add_argument("--name"); ap.add_argument("story", nargs="*")
    a = ap.parse_args()
    if a.ask:
        d = a.work / a.ask
        (d / "answer.txt").unlink(missing_ok=True)
        (d / "ask.tmp").write_text(" ".join(a.story), encoding="utf-8"); os.replace(d / "ask.tmp", d / "ask.lua")
        end = time.monotonic() + a.order + 5
        while not (d / "answer.txt").exists():
            if time.monotonic() > end: sys.exit("no answer")
            time.sleep(0.05)
        time.sleep(0.05); print((d / "answer.txt").read_text(encoding="utf-8"), end=""); return
    a.story = [f for s in a.story for f in (sorted(glob.glob(s)) or [s])]           # PowerShell leaves *.lua as it is
    env_setup = SETUPS[a.setup]
    code = env_setup.get("BOF2_LANG", "")
    start = Path(a.start)
    name = a.name or f"{a.setup}-{start.stem if a.start != 'new' else 'new'}"
    data = (a.work / name).resolve()
    for _ in range(40):                                  # the game that had this folder may still be closing
        try:
            if data.exists(): shutil.rmtree(data)
            break
        except PermissionError: time.sleep(0.25)
    (data / "found" / "album").mkdir(parents=True)
    (data / "config.ini").write_text("[General]\nAutosave = 0\nRetroAchievements = 0\n")
    if code:
        (data / "languages").mkdir()
        for p in (a.patches.iterdir() if a.patches else []): shutil.copy(p, data / "languages")
    if start.suffix == ".srm":
        saves = data / "saves" / code if code else data / "saves"
        saves.mkdir(parents=True)
        raw = start.read_bytes()
        (saves / "save.srm").write_bytes(convert(raw) if code in OWN_CODE else raw)
    memory_file = a.work / "memory.json"
    memory = json.loads(memory_file.read_text()) if memory_file.exists() else {}
    learned, atlas = {}, {}
    roads = {}
    for f in a.work.glob("atlas-*.json"): roads.update(json.loads(f.read_text()))
    env = {k: v for k, v in os.environ.items() if not k.startswith("BOF2_")}
    env_setup = dict(env_setup, **({"BOF2_WS": a.width} if a.width else {}))
    env.update(env_setup, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001",
               SNESRECOMP_LUA_PORT=str(a.port), SNESRECOMP_LUA_PAUSED="1", BOF2_TTS_LOG=str(data / "text.txt"))   # every page of dialogue, to read what happened
    env["BOF2_OPTIONS"] += ",ReadAloud=1"
    if env_setup["BOF2_WS"] != "0": env["SNESRECOMP_WS_CENTER"] = "1"
    cmd = [str(Path(a.exe).resolve()), "--no-launcher", "--rom", a.rom, "--data-dir", str(data), "--unpaced"]
    if start.suffix == ".sav": cmd += ["--load-state", str(start.resolve())]
    log = open(data / "game.log", "w")
    proc = subprocess.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT,
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0) | getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0))
    book = open(data / "run.txt", "w", encoding="utf-8")
    t0, ok, frame = time.monotonic(), True, 0

    def take(text):
        for line in text.splitlines():
            if line.startswith("ATLAS "):
                m = line.split(); atlas[f"{m[1]}.{m[2]}"] = [int(v) for v in m[3:]]
                continue
            m = re.match(r"MEM (\S+) (.*)", line)
            if m:
                learned[m[1]] = float(m[2]) if re.fullmatch(r"-?[\d.]+", m[2]) else m[2]
                continue
            if line.startswith("RESULT "): last_result[0] = line[7:]; continue
            book.write(line + "\n")
            if a.all or SHOW.match(line): print("  " + line[:420])
        book.flush()

    def play(what, text, limit, soft=False):
        """Run a script to its end. soft: an error is an answer, not the end of the run."""
        nonlocal ok, frame
        r = c.run(slim(text))
        take(r.get("output") or "")
        end = time.monotonic() + limit
        while True:
            st = c.command("status")
            take(st.get("output") or "")
            frame = int(st["frame"])
            if st["error"]:
                if soft: return st["error"]
                ok = False
                print(f"STOPPED in {what}: {st['error'][:400]} (frame {frame})")
                book.write(f"STOPPED in {what}: {st['error']}\n")
                c.run(f'savestate.save("{(data / "found" / "stopped.sav").as_posix()}") game.command("shot","{(data / "found" / "stopped.bmp").as_posix()}") print(story_line()) print(diag()) print("history: "..table.concat(history," / ")) emu.frameadvance()')
                for _ in range(100):
                    s2 = c.command("status"); take(s2.get("output") or "")
                    if not s2["running"]: break
                    time.sleep(0.02)
                return
            if not st["running"]: return
            if time.monotonic() > end:
                ok = False
                print(f"STOPPED in {what}: {limit / 60:.0f} minutes are over (frame {frame})")
                if soft and a.live: ok = True; c.command("stop"); return "too long; stopped"
                return
            time.sleep(0.05)
    def goals():
        nonlocal ok
        r = c.eval('local t = {} for i, g in ipairs(GOALS) do t[i] = g[1] end print("GOALS " .. table.concat(t, "|"))')
        out = (r.get("output") or "") + (c.command("status").get("output") or "")
        names = [n for n in re.search(r"GOALS (.*)", out)[1].split("|") if n] if "GOALS " in out else []
        for i, name_ in enumerate(names, 1):
            for attempt in range(1, 5):
                left = a.minutes * 60 - (time.monotonic() - t0)
                if left < 5: print(f"time is over before {name_}"); ok = False; return
                err = play(name_, f"try_goal({i}, {attempt}) print('RESULT ' .. RESULT .. ' ' .. tostring(WHY))", left, soft=True)
                if not ok: return
                res = last_result[0]
                last_result[0] = ""
                if res.startswith(("done", "already")): break
                why = err or res
                learned[f"fail.{name_}"] = learned.get(f"fail.{name_}", memory.get(f"fail.{name_}", 0)) + 1
                print(f"LESSON {name_}, try {attempt}: {why[:300]}")
                play("notes", "print('  last: ' .. table.concat(history, ' / ', math.max(1, #history - 9))) emu.frameadvance()", 20, soft=True)
            else:
                ok = False
                play("evidence", f'savestate.save(OUT .. "stopped.sav") game.command("shot", OUT .. "stopped.bmp") print("SAY " .. story_line()) print("SAY " .. diag()) emu.frameadvance()', 20, soft=True)
                print(f"STOPPED: {name_} did not work in four tries")
                return
    def live():
        """Orders one at a time from the folder: ask.lua in, answer.txt out (robot.py --ask NAME "lua"). quit() ends it."""
        print("ready", flush=True)
        ask, idle = data / "ask.lua", time.monotonic()
        while time.monotonic() - idle < a.minutes * 60:
            if not ask.exists(): time.sleep(0.1); continue
            text = ask.read_text(encoding="utf-8"); ask.unlink()
            if text.strip() == "quit()": (data / "answer.txt").write_text("bye"); return
            book.flush(); at = book.tell()
            pages = data / "text.txt"
            was = pages.stat().st_size if pages.exists() else 0
            err = play("order", " " + text, a.order, soft=True)
            book.flush()
            with open(data / "run.txt", encoding="utf-8") as f: f.seek(at); said = f.read()
            if pages.exists():
                with open(pages, "rb") as f: f.seek(was); said += "".join(f"  \" {t}\n" for t in f.read().decode("utf-8", "replace").splitlines())
            (data / "answer.tmp").write_text(said + (f"ERROR {err}\n" if err else ""), encoding="utf-8")
            os.replace(data / "answer.tmp", data / "answer.txt")
            idle = time.monotonic()
            if proc.poll() is not None: return

    last_result = [""]
    try:
        with connect(a.port, proc) as c:
            for lib in (ROOT / "tools/route/lua/bof2.lua", ROOT / "tools/route/lua/testtools.lua", HERE / "player.lua"):
                c.eval(slim(lib.read_text(encoding="utf-8")))
            c.eval(f'OUT = "{(data / "found").as_posix()}/" ALBUM = {str(a.album).lower()} FAST = {str(a.fast).lower()} SETUP = "{a.setup}" '
                   + (f'OWN_CODE = "{code}" ' if code in OWN_CODE else "") + f'GBA = {lua(a.gba) if a.gba else "nil"}')
            items = list(memory.items())
            for i in range(0, len(items), 200):
                c.eval("".join(f"MEMORY[{json.dumps(k)}] = {lua(v)} " for k, v in items[i:i + 200]))
            items = list(roads.items())
            for i in range(0, len(items), 200):
                c.eval("".join(f'ATLAS["{k}"] = {{{",".join(f"[{n}]=true" for n in v)}}} ' for k, v in items[i:i + 200]))
            if a.survey: c.eval("PART, PARTS = " + a.survey.replace("/", ", "))
            c.eval((HERE / "watch.lua").read_text(encoding="utf-8"))
            if a.setup == "gba" and a.gba: c.eval('print(game.command("gba", "rom " .. GBA))')
            todo = ([ROOT / "tools/route/lua/0_own_intro.lua"] if code in OWN_CODE and start.suffix != ".sav" else [])
            todo += [HERE / "load.lua"] if start.suffix == ".srm" else []
            for seg in todo + [Path(s) for s in a.story] + ([HERE / "survey.lua"] if a.survey else []):
                play(seg.stem, seg.read_text(encoding="utf-8"), max(5, a.minutes * 60 - (time.monotonic() - t0)))
                if not ok: break
            if ok and a.live: live()
            elif ok: goals()
            if proc.poll() is None and ok:
                c.run(f'savestate.save("{(data / "end.sav").as_posix()}") emu.frameadvance()')
                time.sleep(0.3)
    except (OSError, RuntimeError) as e:
        ok = False
        code_now = proc.poll()
        print(f"CRASH: the game went away: {e}; exit code {code_now}")
    finally:
        if proc.poll() is None: proc.kill()
        proc.wait()
        log.close(); book.close()
    if atlas: (a.work / f"atlas-{a.survey.split('/')[0]}.json").write_text(json.dumps(atlas))
    now = json.loads(memory_file.read_text()) if memory_file.exists() else {}   # another robot may have written meanwhile
    now.update(learned)
    memory_file.write_text(json.dumps(now, indent=0, sort_keys=True))
    text = (data / "game.log").read_text(errors="replace")
    centre = [m[0] for m in re.findall(r"\[ws_center\] frame \d+: (\w+) differs on \d+ lines \([\d-]+\), x (\d+)-(\d+)", text)
              if int(m[1]) < 250 and int(m[2]) > 5           # a battle view that slides shows its new edge one frame early
              # At 32:9 someone past the far left edge has the sprite number of someone on the right; only the check mixes them up.
              and not (m[0] == "OBJ" and env_setup["BOF2_WS"] == "32:9")]
    if centre: print(f"BUG centre: the middle of the wide picture differs on {len(centre)} frames: {sorted(set(centre))}")
    for line in sorted(set(re.findall(r".*(?:refus|mismatch|assert|unhandled|corrupt|FATAL|Error).*", text)))[:8]: print("LOG " + line[:300])
    print(f"{'DONE' if ok else 'NOT DONE'} {name}: {frame} frames, {frame / 3600:.0f} game minutes in {time.monotonic() - t0:.0f} s; {data.name}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
