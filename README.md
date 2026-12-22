# Breath of Fire II Recomp

A native recompilation of **Breath of Fire II** (SNES, USA) for PC, built on
[snesrecomp](https://github.com/rages4calm/snesrecomp).

**Discord:** `chrono.trigger` (project author) · [**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP)

> **Bring your own ROM.** You must legally own a copy of the game. No ROM data is
> distributed with this project, in the repository or in any release. The recompiled C
> is generated locally from your own copy and is never committed.

## Status

In development. There is no release yet. The original English script is the default,
and every option will be off until you turn it on.

## ROM identity

| | |
|---|---|
| File | `Breath of Fire II (USA).sfc` |
| Publisher | Capcom |
| Mapping | HiROM, 3 MB |
| Region | USA (North America) |
| CRC32 | `67cdacc5` |
| SHA-256 | `fede9d4aec8c35ed11e2868c3c517bce53ee3e6af724085c92500e99e43e63de` |

`tools/regen.sh` and the game refuse any other ROM.

## Build

```sh
git submodule update --init --recursive
bash tools/regen.sh --rom "/path/to/Breath of Fire II (USA).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
```

Keep the ROM outside the repository. `.gitignore` blocks it, saves, patches and the
generated C from being committed.

## Run

```sh
./build/BreathOfFire2SNESRecomp --rom "/path/to/Breath of Fire II (USA).sfc"
```

Without a ROM on the command line, the game asks for one with a file picker.
This project does not use recomp-ui.

## Layout

| Path | What lives there |
|---|---|
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml` |
| `src/` | Host code for this game |
| `src/gen/` | Generated C. Never committed |
| `snesrecomp/` | Framework submodule |
| `tools/` | `regen.sh` and the headless test route |

## Credits

- [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) by mstan and contributors, the static
  recompilation framework this port is built on (this project uses [a fork](https://github.com/rages4calm/snesrecomp)).
- [SDL](https://github.com/libsdl-org/SDL) (window, input, audio).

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
