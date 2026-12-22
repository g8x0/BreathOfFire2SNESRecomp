"""The client in the running game against the real Archipelago: a room its generator made, hosted by its server on 127.0.0.1.

    python tools/test/ap/real_room.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --state 7_save.sav --data DIR
                                      --server C:/ProgramData/Archipelago/ArchipelagoServer.exe --room AP_*.zip [--port 5400]

The room: "Ryu" (Breath of Fire II, death_link on), "Bow" (Breath of Fire II) and "Finder" (ChecksFinder, played by this
script). bof2.apworld must be in custom_worlds when the room is generated. Two games run at once. Needs websockets."""
from __future__ import annotations

import argparse
import io
import json
import os
import pickle
import re
import shutil
import subprocess
import time
import zipfile
import zlib
from pathlib import Path

from websockets.sync.client import connect

import ap_test as T
from ap_test import BASE, Game, check

PASSWORD = "kipw"
CHESTS = {54: (0x23, 59, 38), 55: (0x24, 34, 45), 57: (0x28, 20, 30)}


class Plain(pickle.Unpickler):
    """The multidata holds Archipelago's own small classes; plain stand-ins are enough to read it, and run nothing."""
    def find_class(self, module: str, name: str):
        return type(name, (tuple,), {"__new__": lambda cls, *a: tuple.__new__(cls, a)})


class Server:
    def __init__(self, folder: Path, exe: str, data: Path, port: int) -> None:
        self.args, self.path, self.n = (exe, data, port), folder / "server.txt", 0
        self.path.write_text("")
        self.start()

    def start(self) -> None:
        exe, data, port = self.args
        self.n += 1
        self.out = self.path.open("a")
        self.proc = subprocess.Popen([exe, "--host", "127.0.0.1", "--port", str(port), "--password", PASSWORD, str(data)], stdin=subprocess.PIPE,
                                     stdout=self.out, stderr=subprocess.STDOUT, text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        T.STARTED.append(self.proc)
        if not self.wait("server listening", self.n, 40):
            raise RuntimeError("the server did not start: " + self.log()[-600:])

    def log(self) -> str:
        return self.path.read_text(encoding="utf-8", errors="replace")

    def wait(self, text: str, n: int = 1, seconds: float = 12) -> bool:
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if len(re.findall(text, self.log())) >= n:
                return True
            time.sleep(0.05)
        return False

    def say(self, line: str) -> None:
        self.proc.stdin.write(line + "\n")
        self.proc.stdin.flush()

    def stop(self) -> None:
        self.say("/exit")
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
        self.out.close()


class Finder:
    def __init__(self, port: int) -> None:
        self.ws = connect(f"ws://127.0.0.1:{port}", max_size=None)
        self.ws.recv(10)
        self.send(cmd="Connect", password=PASSWORD, game="ChecksFinder", name="Finder", uuid="finder", items_handling=7, slot_data=False,
                  tags=["DeathLink"], version={"major": 0, "minor": 6, "build": 8, "class": "Version"})
        for _ in range(9):
            for m in json.loads(self.ws.recv(10)):
                if m["cmd"] == "Connected":
                    self.places = m["missing_locations"] + m["checked_locations"]
                    return
        raise RuntimeError("Finder was not let in")

    def send(self, **m) -> None:
        self.ws.send(json.dumps([m]))


def main() -> None:
    ap = argparse.ArgumentParser()
    for name in ("exe", "rom", "state", "data", "server", "room"):
        ap.add_argument("--" + name, required=True)
    ap.add_argument("--port", type=int, default=5400)
    T.A = A = ap.parse_args()
    A.exe = str(Path(A.exe).resolve())
    room = A.port + 5
    folder = Path(A.data)
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    with zipfile.ZipFile(A.room) as z:
        name = next(n for n in z.namelist() if n.endswith(".archipelago"))
        data = folder / "room.archipelago"
        data.write_bytes(z.read(name))
    multi = Plain(io.BytesIO(zlib.decompress(data.read_bytes()[1:]))).load()
    slots = {n: s for s, n in ((s, i[0]) for s, i in multi["slot_info"].items())}
    places = {n: multi["locations"][slots[n]] for n in slots}
    who = {s: n for n, s in slots.items()}

    def given(owner: str, finder: str, only=None) -> int:
        return sum(p[1] == slots[owner] for k, p in places[finder].items() if only is None or k in only)

    server = Server(folder, A.server, data, room)
    try:
        for slot in ("Ryu", "Bow"):
            (folder / slot).mkdir()
            (folder / slot / "archipelago.ini").write_text(f"[Archipelago]\nPassword = {PASSWORD}\n", encoding="utf-8")
        ryu = Game(folder, f"Port={room},Slot=Ryu", A.state, "Ryu")
        A.port += 1
        bow = Game(folder, f"Port={room},Slot=Bow", A.state, "Bow")
        check("Ryu connects", ryu.said("connected as Ryu"))
        check("Bow connects, at the same time", bow.said("connected as Bow"))
        check("compressed, as the server asks", "(compressed" in ryu.log() and "does not support compressed" not in server.log())
        check("the room's DeathLink choice wins", ryu.said("DeathLink is on") and "DeathLink is on" not in bow.log())
        want = {"Ryu": 0, "Bow": 0}
        for name, g in (("Ryu", ryu), ("Bow", bow)):
            g.run("empty_bag()")
            for n, (m, x, y) in list(CHESTS.items())[:2]:
                g.run(f"open({m}, {x}, {y})")
                owner = who[places[name][BASE + n][1]]
                if owner in want:
                    want[owner] += 1
                check(f"{name}'s place {n} is told", server.wait(rf"{name} (sent .* to {owner}|found their .*) \(", 1))
        for name, g in (("Ryu", ryu), ("Bow", bow)):
            check(f"{name} has {want[name]} so far", g.until(f"index() == {want[name]}"), g.get("index()"))

        finder = Finder(room)
        finder.send(cmd="LocationChecks", locations=finder.places)
        for name, g in (("Ryu", ryu), ("Bow", bow)):
            want[name] += given(name, "Finder")
            g.run("empty_bag()")
            check(f"{name} gets {given(name, 'Finder')} from ChecksFinder", g.until(f"index() == {want[name]}"), g.get("index()"))
            check("  and says who sent it", not given(name, "Finder") or "from Finder" in g.log())

        server.say("/hint Ryu D-R-Key")
        check("a hint from the server", ryu.said("Hint: your D-R-Key is at "))
        server.say("/send Bow FireRock")
        want["Bow"] += 1
        check("the host's /send", bow.until(f"index() == {want['Bow']}") and bow.get("bag(0x3A)") >= 1)

        server.stop()
        check("the lost connection is said", ryu.said("connection lost") and bow.said("connection lost"))
        m, x, y = CHESTS[57]
        ryu.run(f"open({m}, {x}, {y})")
        server.start()
        end = time.monotonic() + 45
        owner = who[places["Ryu"][BASE + 57][1]]
        while time.monotonic() < end and ryu.log().count("connected as Ryu") < 2:
            ryu.run("frames(10)")
            time.sleep(0.03)
        check("back after a restart", ryu.said("connected as Ryu", 2, 5))
        if owner in want:
            want[owner] += 1
        check("the place found meanwhile is told", server.wait(r"Ryu (sent .* to \w+|found their .*) \(", 3))
        check("nothing twice", ryu.until(f"index() == {want['Ryu']}") and not ryu.until(f"index() > {want['Ryu']}", 2), ryu.get("index()"))
        check("Bow is back too", bow.said("connected as Bow", 2, 40) and bow.until(f"index() == {want['Bow']}"), bow.get("index()"))

        finder = Finder(room)
        finder.send(cmd="Bounce", tags=["DeathLink"], data={"time": time.time(), "source": "Finder", "cause": "Finder hit a mine"})
        check("DeathLink from another game", ryu.said("your party falls in the next battle"))
        check("only for those who have it on", "falls in the next battle" not in bow.log())

        ryu.run("sflag(0xAD, true) frames(60)")
        check("the goal counts on the server", server.wait(r"Ryu \(Team #1\) has completed their goal"))
        check("and frees the items Ryu still had", bow.until(f"index() > {want['Bow']}") if given("Bow", "Ryu") > 3 else True, bow.get("index()"))
        ryu.quit()
        bow.quit()
    finally:
        for g in ("ryu", "bow"):
            if g in locals():
                locals()[g].kill()
        server.stop() if server.proc.poll() is None else None
    print("FAILED: " + ", ".join(T.FAILED) if T.FAILED else "all passed")
    raise SystemExit(bool(T.FAILED))


if __name__ == "__main__":
    main()
