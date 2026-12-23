<h1 align="center"><img src="docs/images/logo.png" alt="Breath of Fire II Recomp" width="720"></h1>

A native recompilation of **Breath of Fire II** (SNES, USA) for Windows, built on
[snesrecomp](https://github.com/rages4calm/snesrecomp).

The game runs as a PC program from your own ROM. It plays as the original until you turn an option on. Settings live in
the Breath of Fire II Companion, the launcher, and in the in-game settings menu.

**Discord:** `chrono.trigger` (project author) · [**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP)

<p align="center">
  <img src="docs/images/ultrawide-world.png" alt="The world map in 32:9 ultrawide" width="98%">
</p>
<p align="center">
  <img src="docs/images/town.png" alt="Ryu in a town with canals and waterfalls" width="49%">
  <img src="docs/images/battle.png" alt="A battle in a cave" width="49%">
</p>

> **You need your own copy of the game.** No ROM data is in this repository or in any release. The recompiled C is
> generated from your own copy and is never committed.

## Quick start (players)

1. Download the latest `breathoffire2-x.y.z-windows-x64.zip` from
   [**Releases**](https://github.com/rages4calm/BreathOfFire2SNESRecomp/releases) and unzip it anywhere you can write.
2. Run **Breath of Fire II Companion.exe**, choose your own **Breath of Fire II (USA)** SNES ROM (`.sfc` or `.smc`) and
   press **Play**.
3. Change settings in the Companion, or **while playing with Esc** (**Select+L** on a controller). Updates come from
   the Companion's **Updates** page and keep your saves and settings.

You need Windows 10 or 11, 64-bit. The Companion also needs Microsoft's free
[.NET 8 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/8.0) (x64); Windows offers the download if it is
missing. The game itself does not need it: `BreathOfFire2SNESRecomp.exe` asks for the ROM when you start it alone.

## Controls and the in-game menu

| Keyboard | SNES button | | Hotkey | Default |
|---|---|---|---|---|
| Arrow keys | D-pad | | **In-game settings** | **Esc** |
| X | A (confirm) | | Fast-forward (hold) | Tab |
| Z | B (cancel) | | Rewind | F8 |
| S | X (menu) | | Save state, slots 1-4 | Shift+F1 to Shift+F4 |
| A | Y | | Load state, slots 1-4 | F1 to F4 |
| C / V | L / R | | Save-state list, all slots | F7 |
| Enter | Start | | Window or fullscreen | Alt+Enter |
| Right Shift | Select | | Screenshot | Print Screen |
| | | | Field Guide, when it is on | M |
| | | | Change party, when it is on | E |

**On a controller:** **Select+L** opens the settings, **Select+R** the save states, **Select+R3** rewinds. **R3**
opens the Field Guide and **L3** changes the party, when those are on. Everything
can be changed in the Companion. More in [docs/CONTROLS.md](docs/CONTROLS.md).

## Screenshots

**Ultrawide battles, 32:9.** The ground goes on at the sides with its own tiles.

<p align="center">
  <img src="docs/images/battle-32x9.png" alt="A battle in 32:9 with Ryu, Rand, Spar and Nina" width="98%">
</p>

**The original picture and 16:9,** at the same spot.

<p align="center">
  <img src="docs/images/widescreen-compare.png" alt="The same place at 4:3 on the left and at 16:9 on the right" width="98%">
</p>

**Settings while you play (Esc)** and **Breath of Fire II Companion,** the launcher.

<p align="center">
  <img src="docs/images/settings-gameplay.png" alt="The Gameplay page of the in-game settings" width="36%">
  <img src="docs/images/companion.png" alt="The Play page of Breath of Fire II Companion" width="61%">
</p>

**Shaders:** none, CRT Soft and CRT-Royale.

<p align="center">
  <img src="docs/images/shader-compare.png" alt="The same spot with no shader, with CRT Soft and with CRT-Royale" width="98%">
</p>

<p align="center">
  <img src="docs/images/hometown.png" alt="HomeTown" width="49%">
  <img src="docs/images/field-menu.png" alt="The game's own menu with four party members" width="49%">
</p>

**Enemy HP**, here in 32:9.

<p align="center">
  <img src="docs/images/enemy-hp-32x9.png" alt="A 32:9 battle with an HP bar and numbers under each enemy" width="98%">
</p>

**The Field Guide:** a map that fills in as you walk, and a book of the monsters you have fought.

<p align="center">
  <img src="docs/images/field-guide.png" alt="The Field Guide's map of Windia and its page about the monster Devilkid" width="98%">
</p>

**Definitive names:** a small sign shows what kind of gear it is, in the bag, in shops and in battle.

<p align="center">
  <img src="docs/images/gear-signs.png" alt="The bag, the weapon shop and a battle's item list with a small sword, dagger, bow, claw, staff or armor sign in front of each piece of gear" width="98%">
</p>

**Archipelago:** the game tells you what you send and receive.

<p align="center">
  <img src="docs/images/archipelago.png" alt="HomeTown in 32:9 with the message that Archipelago is connected" width="98%">
</p>

## Features

You never have to edit a file. Every option is in the Companion, and nearly all of them are in the game too (Esc). The
game plays as the original until you turn something on; only a crash of the original is fixed from the start.

### Picture
- **Widescreen** in 16:9, 21:9, 32:9 or fitted to your screen: more of the towns, dungeons, world map and battle
  grounds, drawn from the game's own maps. Menus and story pictures keep their width.
- **Shaders:** CRT Soft, LCD grid, HQ2x to HQ4x, xBRZ, sharp and warm composite, and RetroArch's CRT-Royale,
  crt-guest-advanced, crt-geom, crt-easymode, ScaleFX and Blargg NTSC.
- **No sprite flicker** when many characters stand in a row.
- **Fit:** TV or square pixels, smoothing, whole-number scaling, blurred borders.
- **Smooth motion** for 75, 120, 144 and 240 Hz: the map and the characters glide between the game's 60
  pictures a second, with nothing blended ([docs/SMOOTH_MOTION.md](docs/SMOOTH_MOTION.md)).
- **Palette packs**: other colours for characters, enemies and dragons, made by people. None comes with
  the game ([docs/PALETTE_PACKS.md](docs/PALETTE_PACKS.md)).
- **Frame pacing** for 60 Hz, other refresh rates and variable refresh screens (G-Sync, FreeSync).

### Play
- **Hold to sprint:** hold B to walk twice as fast, or always run. The original has no such button.
- **Text speed:** original, fast or instant.
- **Random battles:** none, 1/4, 1/2, normal, or up to 16 times as many. **Experience and zenny** up to
  16x.
- **Battle speed** 2x to 4x: attacks and spells play out faster; menus, messages and music do not.
- **Save anywhere:** twelve save-state slots with pictures, and **Resume** to go on where you quit.
- **Rewind** through the last 6, 12 or 24 seconds, also out of a battle.
- **Fast-forward** at 2x to 16x or without a limit, and screenshots.
- **Safe saves:** a save at a Dragon God statue is on disk within a second, and the one before is kept.
- **Lifetime stats and a speedrun timer** with splits ([docs/STATS.md](docs/STATS.md)).

### Sound
- **Music packs:** choose a downloaded MSU-1 pack in the Companion and play. Songs it lacks play the original music
  ([docs/MUSIC.md](docs/MUSIC.md)).
- **Jukebox:** all 47 songs from your own ROM, in the Companion and in the game ([docs/JUKEBOX.md](docs/JUKEBOX.md)).
- **Read aloud:** a Windows voice reads dialogue, shop talk and battle messages, with or without large captions
  ([docs/READ_ALOUD.md](docs/READ_ALOUD.md)).
- **Fast-forward** keeps the music at its normal speed.

### Fixes for the original game
- A **crash at the weapon shop** is fixed.
- **Slowdown in busy battles** can be removed.
- **Bugs that change battles** each have a switch, off at first: the Ag-Up spell doing nothing, the shamans' luck bonus,
  Kuwadora, Babaruku, and enemies that ignore their own HP and AP ([docs/FIXES.md](docs/FIXES.md)).

### Comfort
- **Less flashing,** wavy pictures held still, and colour-blind filters with adjustable strength.

### Controls and services
- **Controllers:** Xbox, PlayStation, Switch and most other pads, plugged in at any time. You choose which face button
  confirms. Every key, button and hotkey can be changed.
- **Mouse** in the game's own menus, shops and battles ([docs/MOUSE.md](docs/MOUSE.md)).
- **RetroAchievements** in Casual mode, with sign-in in the Companion and in the game
  ([docs/RETROACHIEVEMENTS.md](docs/RETROACHIEVEMENTS.md)).
- **Breath of Fire II Companion:** checks your ROM, changes every setting, backs up saves, and updates the game with one
  button.

### Battles and menus
- **Enemy HP** as a bar, with or without numbers.
- **Shops** show how each member's stats would change and how many of the item you own.
- **Clearer descriptions** with the numbers behind items and spells, and a **bag** that keeps itself in order
  ([docs/BATTLES_AND_MENUS.md](docs/BATTLES_AND_MENUS.md)).
- **From your own Game Boy Advance copy:** its portraits and its battle screen ([docs/GBA.md](docs/GBA.md)).

### Definitive Edition and party
- **The hack's rules, numbers and names** as separate switches on the original game, with a sign for
  each kind of gear in front of its name. The story keeps its original text.
- **Shared experience,** and **changing the party** while you walk.
- **Damage up to 9999, stats up to 999,** and playing on after the ending ([docs/DEFINITIVE.md](docs/DEFINITIVE.md)).

### Field Guide
Press M or R3 while you walk.
- **Map** of where you have been, with chests, exits and your own notes, and the **world map** you have seen.
- **Monsters** you have fought: strength, weak spots, drops and where they live.
- **Shamans:** every union for your party, with what it changes. **Township:** who can move in and what they do.
- A short **notice** when someone could still move to your town ([docs/FIELD_GUIDE.md](docs/FIELD_GUIDE.md)).

### Randomizer and multiworld
- **Randomizer:** chests, dressers, sunken chests, shops and enemy drops, by seed. Every seed can be finished, and each keeps
  its own saves ([docs/RANDOMIZER.md](docs/RANDOMIZER.md)).
- **Archipelago:** play with friends across many games. The client is in the game and the Companion guides you into a room
  ([docs/ARCHIPELAGO.md](docs/ARCHIPELAGO.md)).

### Languages

- **Translations from your own patch files:** Spanish, Brazilian Portuguese, German and a new English one. Add the
  patch in the Companion, as downloaded, and choose the language there or in the Esc menu.
- Each language keeps its own saves. What works in which one is in [docs/LANGUAGES.md](docs/LANGUAGES.md).

## FAQ

**Which ROM works?** Only the unpatched USA version below, with or without a 512-byte copier header. The game and the
Companion check it and refuse any other file.

**Where are my saves?** In the `saves` folder beside the game, with your settings. If you start it from RecompLauncher,
they are in RecompLauncher's data folder.

**The Companion does not start.** Install the .NET 8 Desktop Runtime (link above).

**Windows warns about an unknown publisher.** The programs are not signed. Compare the zip with the `.sha256` file on the
release page.

**No controller is listed in the Companion.** `SDL3.dll` must be beside the game; unzip the whole download again. On a
handheld, switch the controls to gamepad mode.

## ROM identity

| | |
|---|---|
| File | `Breath of Fire II (USA).sfc` |
| Publisher | Capcom |
| Mapping | HiROM, 3 MB (3145728 bytes) |
| Region | USA (North America) |
| CRC32 | `67cdacc5` |
| SHA-256 | `fede9d4aec8c35ed11e2868c3c517bce53ee3e6af724085c92500e99e43e63de` |

## Build

You need CMake, Ninja, clang (llvm-mingw), Python 3 and, for the launcher, the .NET 8 SDK.

```sh
git submodule update --init --recursive
bash tools/regen.sh --rom "/path/to/Breath of Fire II (USA).sfc"
bash tools/shaders/fetch_slang.sh        # optional: the RetroArch shaders
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSNESRECOMP_LIBRASHADER=ON
cmake --build build -j 8
```

Keep the ROM outside the repository. `.gitignore` blocks it, saves, patches and the generated C from being committed.

The release zip is made with `scripts/package_release.sh` and tested with `scripts/test_release.py`.

## Run

```sh
./build/BreathOfFire2SNESRecomp --rom "/path/to/Breath of Fire II (USA).sfc"
```

`--data-dir <folder>` keeps settings and saves in another folder. `--version` prints the version.

## Layout

| Path | What lives there |
|---|---|
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml` |
| `src/` | Host code for this game |
| `src/gen/` | Generated C. Never committed |
| `launcher/` | The Breath of Fire II Companion |
| `scripts/` | Packaging and release tests |
| `tools/` | `regen.sh`, the headless test route, developer test tools |
| `snesrecomp/` | Framework submodule |

## Credits

- [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) by mstan and contributors, the static recompilation
  framework this port is built on (this project uses [a fork](https://github.com/rages4calm/snesrecomp)).
- snesrev ([zelda3](https://github.com/snesrev/zelda3), [smw](https://github.com/snesrev/smw)) and elzo_d (LakeSnes),
  whose SNES hardware code the framework builds on.
- [SDL](https://github.com/libsdl-org/SDL): window, input and sound.
- [RetroAchievements](https://retroachievements.org) and
  [rcheevos](https://github.com/RetroAchievements/rcheevos).
- [librashader](https://github.com/SnowflakePowered/librashader) and the authors of the
  [libretro shaders](https://github.com/libretro/slang-shaders), named in each shader file.
- The authors of the translations the game can use, named in [docs/LANGUAGES.md](docs/LANGUAGES.md).
- MSU-1 music packs: Cubear (track numbers), Nolan, JUD6MENT and Craig. No pack is included ([docs/MUSIC.md](docs/MUSIC.md)).
- All other libraries and their licences: [THIRD-PARTY.md](THIRD-PARTY.md).

Breath of Fire II is © Capcom. This project is not affiliated with or endorsed by Capcom.

## Community and contact

Discord: **chrono.trigger**

[**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP) · a Discord for AI-assisted retro reverse-engineering, decomp & recomp. I post my work there; join to discuss this project and the others.

[**Gaia Labs**](https://discord.gg/kmcDSSrYXD) · prefer games the old-fashioned way, with disassembly and ROM hacks? Check out my friends' Discord.

## License

This project's own source is under the license in `LICENSE`. The framework
carries its own terms — see `snesrecomp/LICENSE` and
`snesrecomp/THIRD_PARTY_ATTRIBUTION.md`. Neither covers the game data, which
is not distributed here.
