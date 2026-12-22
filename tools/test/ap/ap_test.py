"""The Archipelago client in the running game, against tools/test/ap/room.py on 127.0.0.1.

    python tools/test/ap/ap_test.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --state 7_save.sav --data DIR
                                    [--port 5400] [scenario ...]

The build needs SNESRECOMP_ENABLE_LUA and BOF2_TEST_TOOLS. The state is Ryu standing in HomeTown. Headless and silent,
one game at a time. Every scenario is a new room and new saves; all run when none is named."""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROUTE = HERE.parents[1] / "route" / "lua"
sys.path.insert(0, str(ROUTE))
import luaroute  # noqa: E402

A: argparse.Namespace
FAILED: list[str] = []
STARTED: list[subprocess.Popen] = []
LUA = """
local C, D = 0x5630, 0x5650
function bag(i) local n = 0 for s = 0, 47 do if rd8(0x5060 + 2 * s) == i then n = n + 1 end end return n end
function keyitem(k) for a = 0x50C0, 0x50CF do if rd8(a) == k then return 1 end end return 0 end
function flag(base, n) return rd8(base + (n >> 3)) >> (n & 7) & 1 end
function index() return rd16(0x5A44) end
function empty_bag() for s = 0, 95 do mainmemory.write_u8(0x5060 + s, 0) end end
function sflag(n, v) local a = 0x55C0 + (n >> 3) local b, m = rd8(a), 1 << (n & 7) mainmemory.write_u8(a, v and b | m or b & ~m) end
function open(m, x, y) tp(m, x, y + 1, 0) press("Up", 4, 4) press("A", 4, 40) shown() talk_out() end
function shown() local s = "" for i = 1, rd8(0x6540) do s = s .. string.char(rd8(0x6540 + i)) end print("shown " .. s) end
encounters(false)
"""


def check(what: str, ok: bool, detail: object = "") -> None:
    print(f"  {'PASS' if ok else 'FAIL'} {what}{f' ({detail})' if detail != '' and not ok else ''}", flush=True)
    if not ok:
        FAILED.append(what)


class Room:
    def __init__(self, folder: Path, *args: str) -> None:
        self.dir = folder / "room"
        self.proc = subprocess.Popen([sys.executable, str(HERE / "room.py"), "--port", str(A.port + 1), "--dir", str(self.dir), *args])
        STARTED.append(self.proc)
        self.wait("listening")

    def log(self) -> list[str]:
        try:
            return (self.dir / "room.log").read_text(encoding="utf-8").splitlines()
        except OSError:
            return []

    def wait(self, text: str, n: int = 1, seconds: float = 10) -> bool:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if sum(text in line for line in self.log()) >= n:
                return True
            time.sleep(0.05)
        return False

    def order(self, *lines: str) -> None:
        tmp = self.dir / "room.tmp"
        tmp.write_text("\n".join(lines), encoding="utf-8")
        while (self.dir / "room.cmd").exists():
            time.sleep(0.02)
        tmp.rename(self.dir / "room.cmd")
        while (self.dir / "room.cmd").exists():
            time.sleep(0.02)
        time.sleep(0.2)

    def stop(self) -> None:
        self.proc.kill()
        self.proc.wait()


class Game:
    def __init__(self, folder: Path, ap: str = "", state: str | None = None, name: str = "game") -> None:
        self.dir = folder / name
        self.dir.mkdir(parents=True, exist_ok=True)
        env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001",
                   SNESRECOMP_LUA_PORT=str(A.port), SNESRECOMP_LUA_PAUSED="1", BOF2_AP=f"Enabled=on,Host=127.0.0.1,Port={A.port + 1},Slot=Ryu,{ap}")
        self.logfile = (self.dir / "game.log").open("w")
        cmd = [A.exe, "--no-launcher", "--rom", A.rom, "--data-dir", str(self.dir), "--unpaced", *(["--load-state", state] if state else [])]
        self.proc = subprocess.Popen(cmd, env=env, stdout=self.logfile, stderr=subprocess.STDOUT, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        STARTED.append(self.proc)
        self.lua = luaroute.connect(A.port, self.proc)
        for lib in ("bof2.lua", "testtools.lua"):
            self.lua.eval((ROUTE / lib).read_text(encoding="utf-8"))
        self.lua.eval(LUA)

    def run(self, source: str, seconds: float = 120) -> str:
        out = self.lua.run(source).get("output") or ""
        end = time.monotonic() + seconds
        while True:
            st = self.lua.command("status")
            out += st.get("output") or ""
            if st["error"]:
                raise RuntimeError(f"{st['error']} | {self.get('diag()')}")
            if not st["running"]:
                return out
            if time.monotonic() > end:
                raise RuntimeError("the script did not end")
            time.sleep(0.02)

    def get(self, expr: str):
        v = self.lua.eval(f"return {expr}")["values"][0]
        return int(v) if isinstance(v, str) and v.lstrip("-").isdigit() else v       # numbers come as text

    def until(self, expr: str, seconds: float = 15) -> bool:
        """Lets the game run in small steps until expr is true. The network needs real time, the game frames."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if self.get(expr):
                return True
            self.run("frames(10)")
            time.sleep(0.03)
        return False

    def log(self) -> str:
        return (self.dir / "game.log").read_text(encoding="utf-8", errors="replace")

    def said(self, text: str, n: int = 1, seconds: float = 15) -> bool:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if sum(text in line for line in self.log().splitlines() if "[toast]" in line) >= n:
                return True
            self.run("frames(10)")
            time.sleep(0.03)
        return False

    def quit(self) -> None:
        self.lua.run("client.exit(); emu.frameadvance()")
        try:
            self.proc.wait(30)
        except subprocess.TimeoutExpired:
            check("the game quits", False)
        self.kill()
        log = self.log()
        check("no dispatch misses", "dispatch miss" not in log.lower())

    def kill(self) -> None:
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()
        self.logfile.close()


def items(folder: Path) -> None:
    """Own item, another player's item, dresser, items from others, full bag, zenny, save state, reconnect, restart."""
    room = Room(folder, "--place", "54=0x3A", "55=901@2", "0x1002=0x55")
    g = Game(folder, state=A.state)
    check("connects", room.wait("connect Ryu ok"))
    check("says so", g.said("connected as Ryu"))
    g.run("empty_bag() open(0x23, 59, 38)")
    check("own item comes once, from the server", g.until("bag(0x3A) == 1") and g.said("Got FireRock"))
    check("the place is told", room.wait("Ryu check 54 item 58 for Ryu"))
    out = g.run("open(0x24, 34, 45)")
    check("another player's item: short name", "shown PrgrsvSw" in out or "shown Pr" in out, out)
    check("another player's item: told", room.wait("Ryu check 55 item 901 for Pal") and g.said("Sent Progressive Sword Upgrade to Pal"))
    check("and nothing comes", g.get("index()") == 1 and g.get("bag(rom8(0x63D3A + 55))") == 0)
    purse = g.get("rd16(0x504A) + 65536 * rd8(0x504C)")
    g.run("local o = 0x5B500 + rom16(0x5B500 + 2 * 0x74) for i = 0, rom8(o) - 1 do local r = o + 1 + 4 * i "
          "if rom8(r + 3) == 2 then open(0x74, rom8(r), rom8(r + 1)) end end")
    check("dresser: 1000 zenny", g.until("index() == 2") and g.get("rd16(0x504A) + 65536 * rd8(0x504C)") == purse + 1000)

    room.order("send 0x7B", "send 0xE3", "send 1")
    check("three items from Pal", g.until("index() == 5") and g.get("bag(0x7B) + bag(0xE3) + bag(1)") == 3)
    check("with the names", g.said("Got DragonSD from Pal") and g.said("Got HeroAR from Pal"))
    check("kinds are the game's", g.get("rd8(0x5061) == 1 and rd8(0x5063) == 0x11 and rd8(0x5065) == 0x21"))

    g.run("for s = 0, 47 do if rd8(0x5060 + 2 * s) == 0 then mainmemory.write_u8(0x5060 + 2 * s, 2) mainmemory.write_u8(0x5061 + 2 * s, 1) end end")
    room.order("send 4")
    check("a full bag waits", g.said("Your bag is full. Make room for Van-Ext") and g.get("index()") == 5)
    g.run("frames(400)")
    check("and says it once", sum("bag is full" in l for l in g.log().splitlines()) == 1)
    g.run("mainmemory.write_u8(0x5060, 0)")
    check("then it comes", g.until("index() == 6") and g.get("bag(4)") == 1)

    state = str(folder / "mid.sav").replace("\\", "/")
    g.run(f'empty_bag() savestate.save("{state}") emu.frameadvance()')
    room.order("send 5", "send 6")
    check("two more", g.until("index() == 8"))
    g.run(f'savestate.load("{state}") emu.frameadvance()')
    check("an older state gets them again, once", g.until("index() == 8") and g.get("bag(5) + bag(6)") == 2)

    room.order("drop")
    check("a lost connection is said", g.said("connection lost"))
    check("and comes back", g.until("false", 1) or room.wait("connect Ryu ok", 2, 30))
    room.order("send 7")
    check("items go on, none twice", g.until("index() == 9") and g.get("bag(5) + bag(6) + bag(7)") == 3)

    room.order("close")
    g.run("frames(60) open(0x28, 20, 30)")
    check("found without a server", g.get("flag(0x5630, 57)") == 1 and not any("check 57" in l for l in room.log()))
    room.order("open")
    end = time.monotonic() + 40
    while time.monotonic() < end and not room.wait("check 57", 1, 0.1):
        g.run("frames(5)")
    check("told after the server is back", room.wait("check 57", 1, 1))
    check("and its item comes", g.until("index() == 10"))

    room.order("hint 58")
    check("a hint names item and place", g.said("Hint: your ") and g.said(" is at "))
    g.run("sflag(0xAD, true)")
    check("the goal is told", g.said("Your goal is complete") and room.wait("status 30"))
    g.quit()
    room.stop()


def saves(folder: Path) -> None:
    """The battery save knows how many items it has; a restart brings the rest; other rooms have other saves."""
    room = Room(folder)
    g = Game(folder, state=A.state)
    g.said("connected as")
    g.run("empty_bag()")
    room.order("send 0x3A", "send 0x3B")
    check("two items before saving", g.until("index() == 2"))
    g.run("""face(1) press("A", 3, 40) check("the statue answers", mode() == 4) talk_out(6000, 60)""")   # as 7_save.lua
    room.order("send 0x3E")
    check("one after it", g.until("index() == 3"))
    g.quit()
    load = """wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
        for _ = 1, 40 do if rd8(0x1D69) ~= 0 then break end press("Start", 4, 60) end
        for _ = 1, 30 do if map() ~= 0x26C then break end press("A", 4, 60) end wait_until(free, 900, "loaded game")"""
    g = Game(folder)
    g.run(load)
    check("the save has two and gets the third", g.until("index() == 3") and g.get("bag(0x3A) == 1 and bag(0x3B) == 1 and bag(0x3E) == 1"))
    g.run("frames(300)")
    check("and no more", g.get("index()") == 3)
    room.order("room TESTROOM2")
    check("a new room while playing: nothing goes in or out", g.said("the server has a new room", 1, 40))
    room.order("send 0x3A")
    g.run("frames(300)")
    check("no item of the new room", g.get("index()") == 3)
    g.quit()
    g = Game(folder)
    g.run('wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen") frames(60)')
    folders = sorted(p.name for p in (g.dir / "saves/ap").iterdir() if p.is_dir())
    check("the new room has its own saves", folders == ["TESTROOM1-Ryu", "TESTROOM2-Ryu"], folders)
    g.quit()
    room.stop()
    g = Game(folder)                            # no server at all: the last room goes on
    check("without a server the last room goes on", "TESTROOM2-Ryu" in g.log() and "going on with the last room" in g.log())
    g.kill()


def refused(folder: Path) -> None:
    room = Room(folder, "--password", "right")
    (folder / "game").mkdir(parents=True)
    ini = folder / "game" / "archipelago.ini"
    ini.write_text("[Archipelago]\nPassword = wrong\n", encoding="utf-8")
    g = Game(folder, state=A.state)
    check("a wrong password is said", g.said("assword"))
    check("and not repeated", not room.wait("connect", 2, 3))
    check("it is not in the log", "wrong" not in g.log().lower().replace("wrong password", ""))
    g.quit()
    ini.write_text("[Archipelago]\nPassword = right\n", encoding="utf-8")
    g = Game(folder, state=A.state)
    check("the right one connects", g.said("connected as"))
    g.quit()
    g = Game(folder, "Slot=Nobody", A.state)
    check("a wrong slot is said", g.said("lot"))
    g.quit()
    room.stop()


def deathlink(folder: Path) -> None:
    room = Room(folder, "--death-link")
    g = Game(folder, state=A.state)
    check("the room's option switches it on", g.said("DeathLink is on") and room.wait("tags AP DeathLink", 1, 5) or room.wait("DeathLink", 1, 5))
    room.order("death fell down a well")
    check("it waits for the next battle", g.said("your party falls in the next battle"))
    g.run("""tp(0x23) battle(0x10) local r = 0 for i = 1, 4000 do if i % 12 < 3 then joypad.set(btn("A"), 1) end emu.frameadvance()
        if rd8(0x0FF1) ~= 0 then r = rd8(0x0FF1) break end end print("result " .. r)""")
    check("the party falls", g.get("rd8(0x0FF1)") & 0x40 != 0, g.get("rd8(0x0FF1)"))
    g.run("talk_out(6000, 60)")
    check("the game goes on after it", g.get("free()"))
    check("and it is not sent back", not any(l.startswith("bounce") for l in room.log()))
    g.run("""wait_until(free, 900, "free") for a = 0x1040, 0x1220, 0xA0 do mainmemory.write_u16_le(a + 8, rd16(a + 10)) end save_party() tp(0x23) frames(30) talk_out(3000, 60) wait_until(free, 900, "free") battle(0x10) frames(120)
        for i = 1, 9000 do for a = 0x1000, 0x1200, 0xA0 do if rd16(a + 0x48) > 1 then mainmemory.write_u16_le(a + 0x48, 1) end end
        mainmemory.write_u16_le(0x1448, 2000) if i % 12 < 3 then joypad.set(btn("A"), 1) end emu.frameadvance() if rd8(0x0FF1) ~= 0 then break end end""")
    check("a real defeat", g.get("rd8(0x0FF1)") & 0x40 != 0, g.get("rd8(0x0FF1)"))
    check("is sent once", g.said("DeathLink sent: your party fell") and room.wait("bounce DeathLink", 1, 5) and sum(l.startswith("bounce") for l in room.log()) == 1)
    g.run("talk_out(6000, 60)")
    check("and does not come back to us", not g.said("DeathLink from Ryu", 1, 1))
    g.quit()
    room.stop()


def keys(folder: Path) -> None:
    """A key item that comes early waits; the game's own hand-over is a place."""
    room = Room(folder, "--place", "0x3003=0x3A", "56=0x103", "0x300F=0x3B")
    g = Game(folder, state=A.state)
    g.said("connected as")
    g.run("empty_bag()")
    room.order("send 0x103")
    check("an early key item waits", g.said("Got D-R-Key from Pal. It waits") and g.get("keyitem(3)") == 0)
    g.run("frames(200)")
    check("still waits", g.get("keyitem(3)") == 0)
    g.run(PROMOTER)
    check("the promoter's place is told", room.wait("check 12291 item 58"))
    check("its item comes", g.until("bag(0x3A) == 1"))
    check("and the key joins now", g.until("keyitem(3) == 1") and g.said("D-R-Key is in your bag now"))
    g.quit()
    g = Game(folder, state=A.state, name="healer")
    g.said("connected as")
    g.run("empty_bag()")
    g.run("""mainmemory.write_u8(0x0C8C, 7) mainmemory.write_u8(0x0C8D, 0x15) mainmemory.write_u8(0x0C8E, 0) mainmemory.write_u8(0x0C90, 0x1D)
        frames(120) print("stage", rd8(0x0C8D), rd8(0x0C90))""")
    check("the healer's place is told", room.wait("check 12303 item 59"))
    check("the game's own medicine stays away, the item comes", g.get("keyitem(15)") == 0 and g.until("bag(0x3B) == 1"))
    check("and the player walks on", g.get("free()"))
    g.quit()
    room.stop()
    folder = folder / "vanilla"
    room = Room(folder, "--vanilla")
    g = Game(folder, state=A.state)
    g.said("connected as")
    g.run(PROMOTER)
    check("key items left alone: the game gives it", g.until("keyitem(3) == 1", 3) and not any("check 12291" in l for l in room.log()))
    g.quit()
    room.stop()


def two(folder: Path) -> None:
    """Two players of this game in a room made by the world's own code. They play in turns, one game at a time."""
    made = folder / "made.json"
    subprocess.run([sys.executable, "-B", str(HERE.parents[1] / "apworld" / "check_world.py"), "--export", str(made)], check=True)
    room = Room(folder, "--room", str(made))
    where = {(s, l - BASE): (i - BASE, o) for s, l, i, o in json.loads(made.read_text(encoding="utf-8"))["items"]}
    chests = {54: (0x23, 59, 38), 55: (0x24, 34, 45), 57: (0x28, 20, 30)}
    expect = {1: [], 2: []}
    for name, slot in (("Ryu", 1), ("Bow", 2), ("Ryu", 1)):
        first = not (folder / name).exists()
        g = Game(folder, f"Slot={name}", A.state if first else str(folder / f"{name}.sav"), name)
        check(f"{name} connects", g.said(f"connected as {name}"))
        if first:
            g.run("empty_bag()")
            for n, (m, x, y) in chests.items():
                g.run(f"open({m}, {x}, {y})")
                item, owner = where[slot, n]
                check(f"{name} finds {n} for {('Ryu', 'Bow')[owner - 1]}", room.wait(f"{name} check {n} item {item} for {('Ryu', 'Bow')[owner - 1]}"))
                expect[owner].append(item)
        check(f"{name} has all {len(expect[slot])} items so far", g.until(f"index() == {len(expect[slot])}"), g.get("index()"))
        for item in {i for i in expect[slot] if i < 0x100 and not 0x53 <= i <= 0x56}:
            check(f"  item {item:02X}", g.get(f"bag({item})") == expect[slot].count(item), g.get(f"bag({item})"))
        path = str(folder / f"{name}.sav").replace("\\", "/")
        g.run(f'savestate.save("{path}") emu.frameadvance()')
        g.quit()
    check("they did exchange items", any(where[1, n][1] == 2 for n in chests) and any(where[2, n][1] == 1 for n in chests))
    room.stop()


# The story a moment before the promoter hands over the D-R-Key ($C4:44D6: chapter 1, stage $10, step 7, map $86).
def pictures(folder: Path) -> None:
    """Every kind of message, at 4:3 and at 32:9, for somebody to look at: <data>/pictures/*.bmp"""
    for shape in ("4:3", "32:9"):
        os.environ["BOF2_WS"] = shape
        name = shape.replace(":", "x")
        room = Room(folder / name, "--death-link", "--place", "55=901@2")
        g = Game(folder / name, state=A.state)
        shot = lambda n: g.run(f'frames(2) game.command("hud", "{(folder / f"{name}_{n}.bmp").as_posix()}") frames(3)')
        g.said("connected as")
        shot("connected")
        room.order("send 0x103")
        g.said("It waits")
        g.run("empty_bag() tp(0x24, 34, 46, 0) frames(20) press('Up', 4, 4) press('A', 4, 70)")
        shot("chest")
        g.run("talk_out()")
        g.said("Sent ")
        shot("sent")
        room.order("death fell down a well")
        g.said("next battle")
        room.order("hint 54")
        g.said("Hint")
        shot("many")
        g.quit()
        room.stop()
    del os.environ["BOF2_WS"]


PROMOTER = """tp(0x86, 0x17, 0x1D, 0) for i = 0, 10 do sflag(i, true) end
    mainmemory.write_u8(0x0C8C, 1) mainmemory.write_u8(0x0C8D, 0x10) mainmemory.write_u8(0x0C8E, 7)
    for _ = 1, 40 do joypad.set(btn("Up"), 1) emu.frameadvance() end
    local still = 0 for i = 1, 12000 do if i % 60 < 4 then joypad.set(btn("A"), 1) end emu.frameadvance()
        still = free() and rd8(0x12DE) & 0x80 == 0 and still + 1 or 0 if still > 120 then break end end
    print("stage", rd8(0x0C8D), rd8(0x0C8E))"""
BASE = 0x0B2F0000
SCENARIOS = {f.__name__: f for f in (items, saves, refused, deathlink, keys, two, pictures)}


def main() -> None:
    global A
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--rom", required=True)
    ap.add_argument("--state", required=True)
    ap.add_argument("--data", required=True)
    ap.add_argument("--port", type=int, default=5400)
    ap.add_argument("scenario", nargs="*")
    A = ap.parse_args()
    A.exe, A.state = str(Path(A.exe).resolve()), str(Path(A.state).resolve())
    for name in A.scenario or SCENARIOS:
        print(name, flush=True)
        folder = Path(A.data).resolve() / name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        try:
            SCENARIOS[name](folder)
        except (RuntimeError, OSError) as e:
            check(f"{name}: {e}", False)
        finally:
            for p in STARTED:
                if p.poll() is None:
                    p.kill()
                    p.wait()
    print("ALL PASS" if not FAILED else f"{len(FAILED)} FAILED")
    sys.exit(bool(FAILED))


if __name__ == "__main__":
    main()
