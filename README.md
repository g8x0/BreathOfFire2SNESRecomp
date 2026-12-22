<h1 align="center"><img src="docs/images/logo.png" alt="Breath of Fire II Recomp" width="720"></h1>

A native recompilation of **Breath of Fire II** (SNES, USA) for Windows, built on
[snesrecomp](https://github.com/rages4calm/snesrecomp).

The game runs as a PC program from your own ROM. It plays as the original until you turn an option on. Settings live in
the Breath of Fire II Companion, the launcher, and in the in-game settings menu.

**Discord:** `chrono.trigger` (project author) · [**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP)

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
| Z | B (cancel) | | Rewind | Backspace |
| S | X (menu) | | Save state, slots 1-10 | Shift+F1 to Shift+F10 |
| A | Y | | Load state, slots 1-10 | F1 to F10 |
| C / V | L / R | | Save-state list | F11 |
| Enter | Start | | Window or fullscreen | Alt+Enter |
| Right Shift | Select | | Screenshot | Print Screen |

**On a controller:** **Select+L** opens the settings, **Select+R** the save states, **Select+R3** rewinds. Everything
can be changed in the Companion. More in [docs/CONTROLS.md](docs/CONTROLS.md).

## Screenshots

<p align="center">
  <img src="docs/images/hometown.png" alt="HomeTown" width="49%">
  <img src="docs/images/field-menu.png" alt="The game's own menu with four party members" width="49%">
</p>
<p align="center">
  <img src="docs/images/settings-menu.png" alt="The in-game settings menu with the display rows" width="60%">
</p>
<p align="center">
  <img src="docs/images/shader-compare.png" alt="The same spot with no shader, with CRT Soft and with CRT-Royale" width="98%">
</p>

The shader strip shows no shader, **CRT Soft** and **CRT-Royale**.

## Features

You never have to edit a file. Only one option starts switched on: crashes of the original are fixed.

- **Widescreen** in 16:9, 21:9, 32:9 or fitted to your screen: more of the towns, dungeons, world map and battle
  grounds, drawn from the game's own maps. Menus and story pictures keep their width.
- **Text speed:** original, fast or instant.
- **Run:** hold B to walk twice as fast, or always run.
- **Random battles** from 1/4 to 16 times as many, or none. **Experience and zenny** up to 16x.
- **Fixes:** a crash at the weapon shop is fixed. Bugs that change battles, such as the Ag-Up spell doing nothing, each
  have a switch ([docs/FIXES.md](docs/FIXES.md)), and slowdown in busy battles can be removed.
- **Comfort:** less flashing, and wavy pictures held still.
- **Music packs:** choose a downloaded MSU-1 pack in the Companion and play. Songs it lacks play the original music
  ([docs/MUSIC.md](docs/MUSIC.md)).
- **Jukebox:** all 47 songs from your own ROM, in the Companion and in the Esc menu.
- **Read aloud:** a Windows voice reads dialogue, shop talk and battle messages, with or without large captions.
- **Fast-forward** keeps the music at its normal speed.

- **Save anywhere:** ten save-state slots with pictures, and **Resume on start** to go on where you quit.
- **Rewind:** step back through the last 6, 12 or 24 seconds, also out of a battle.
- **Safe saves:** a save at a Dragon God statue is on disk within a second, and the one before is kept.
- **Fast-forward** at 2x to 16x or without a limit, and screenshots.
- **Shaders:** CRT Soft, LCD grid, HQ2x to HQ4x, xBRZ, sharp and warm composite, and RetroArch's CRT-Royale,
  crt-guest-advanced, crt-geom, crt-easymode, ScaleFX and Blargg NTSC.
- **Picture:** TV or square pixels, smoothing, blurred borders, colour-blind filters, frame pacing for 60 Hz and
  variable refresh screens.
- **RetroAchievements** in Casual mode, with sign-in in the Companion and in the game
  ([docs/RETROACHIEVEMENTS.md](docs/RETROACHIEVEMENTS.md)).
- **Controllers:** Xbox, PlayStation, Switch and most other pads, plugged in at any time. You choose which face button
  confirms.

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
