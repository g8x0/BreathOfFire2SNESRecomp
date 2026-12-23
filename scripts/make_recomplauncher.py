"""make_recomplauncher.py DEFAULT_INI OUT_JSON

Writes recomplauncher.json for the ready-built release. RecompLauncher checks the player's USA ROM by size and CRC32
(read from rom_identity.txt), then starts the game's exe with it. Everything the game writes goes to RecompLauncher's
data folder (--data-dir), which an update never replaces. "new" is the game's own first-run config.ini, so a setting
changed before the first start does not leave a partial file. Only {data}/saves is listed as saves: saves can be
uploaded, and the RetroAchievements sign-in file must never be.
"""
import configparser
import json
import re
import sys
from pathlib import Path

ROM_SIZE = 3145728


def crc32():
    text = (Path(__file__).resolve().parents[1] / "rom_identity.txt").read_text(encoding="utf-8")
    return re.search(r"^\s*expected_crc32\s*[=:]\s*\"?([0-9A-Fa-f]{8})", text, re.M).group(1).lower()


def main(default_ini, out):
    cp = configparser.ConfigParser(interpolation=None, strict=False, delimiters=("=",))
    cp.optionxform = str
    with open(default_ini, encoding="utf-8") as f:
        cp.read_file(f)
    new = {f"{s}/{k}": " ".join(v.split()) if s in ("KeyMap", "GamepadMap") else v.strip()
           for s in cp.sections() for k, v in cp.items(s)}

    def choice(id_, label, group, key, help_, choices, default):
        return {"id": id_, "label": label, "group": group, "help": help_,
                "choices": [{"label": l, "set": {key: v}} for l, v in choices],
                "defaults": {key: new.get(key, default)}}

    manifest = {
        "$schema": "https://recomplauncher.com/schema/recomplauncher.json",
        "format": 1,
        "name": "Breath of Fire II",
        "repo": "rages4calm/BreathOfFire2SNESRecomp",
        "inputs": [{
            "id": "game",
            "label": "Your own Breath of Fire II (USA) cartridge dump for the SNES, .sfc or .smc. It is only read. "
                     "A dump with a 512-byte copier header works too. Other regions and patched ROMs do not.",
            "formats": [{"type": "file", "extensions": ["sfc", "smc"]}],
            "dumps": [{"name": "USA", "size": ROM_SIZE, "crc32": crc32()}],
        }],
        "start": {
            "program": ["BreathOfFire2SNESRecomp.exe", "BreathOfFire2-Linux-x64.AppImage", "BreathOfFire2SNESRecomp"],
            "args": ["--no-launcher", "--data-dir", "{data}", "--rom", "{input:game}"],
            "env": {"SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS": "0"},
        },
        "config": [{"id": "main", "format": "ini", "file": [{"path": "{data}/config.ini"}], "new": new}],
        "saves": ["{data}/saves"],
        "folders": {"saves": [{"path": "{data}/saves"}]},
        "exit_codes": {"0": "ok"},
        "settings": [
            choice("window", "Window or fullscreen", "Display", "Graphics/Fullscreen",
                   "How the game opens. Alt+Enter switches while you play. Press Esc in the game for all the other options.",
                   [("Window", "0"), ("Fullscreen", "1"), ("Fullscreen, changing the display mode", "2")], "0"),
            choice("pacing", "Frame pacing", "Display", "Graphics/FramePacing",
                   "Automatic suits every screen. Pick variable refresh for a G-Sync or FreeSync monitor.",
                   [("Automatic", "auto"), ("Locked (60 Hz screens)", "lock"), ("Variable refresh", "vrr")], "auto"),
            choice("resume", "Resume where you left off", "Game", "General/Autosave",
                   "Quitting keeps the moment in save-state slot 1 and the next start goes on from it.",
                   [("Off", "0"), ("On", "1")], "0"),
            choice("sound", "Sound", "Audio", "Sound/EnableAudio", "Off plays the game silently.",
                   [("On", "1"), ("Off", "0")], "1"),
        ],
    }
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
