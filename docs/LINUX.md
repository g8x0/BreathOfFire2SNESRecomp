# Linux and Steam Deck

The same game and the same Companion. You need your own **Breath of Fire II (USA)** SNES ROM, as on Windows. Nothing of
the game is included.

**It is new.** It starts on Debian, Ubuntu, Fedora, Arch and openSUSE in our tests (launcher, game program and an OpenGL window), but nobody has played it on a real
Linux PC or a Steam Deck yet. Please [say what you find](https://github.com/rages4calm/BreathOfFire2SNESRecomp/issues), good or bad.

Either file works on a 64-bit PC with a distribution from about 2020 or newer and OpenGL:

- **`BreathOfFire2-x.y.z-Linux-x64.AppImage`**: mark it executable (file manager, *Properties*, or `chmod +x`) and open
  it. The game, its settings and your saves live in `~/.local/share/breath-of-fire-2-recomp`; a newer AppImage updates
  that folder and keeps your files. If it says FUSE is missing, start it with `--appimage-extract-and-run`.
  - *In 0.4.0 the AppImage's game ignored every choice made in the Companion (language, patches, settings) and saved beside
    the AppImage file.* Since 0.4.1 it uses them, and the Companion copies those saves into the folder above the first time.
    The old ones stay where they are.
- **`breathoffire2-x.y.z-linux-x64.zip`**: unzip it anywhere and open **Breath of Fire II Companion**. Settings and saves
  stay in that folder, as on Windows.

Nothing has to be installed first: .NET, SDL and everything else the game uses is inside.

**Steam Deck:** in Desktop Mode, add either one to Steam as a non-Steam game. Controllers work as on Windows; **Select+L**
opens the settings in the game.

## What is different from Windows

Not on Linux: the RetroArch slang shaders (CRT-Royale and the others in that group; the built-in CRT, LCD and sharp-pixel
ones are there) and reading dialogue aloud, which uses the voices of Windows. Large captions work. A Direct3D renderer
is not offered.

The Archipelago room password is not encrypted; it is in `archipelago.ini`, which only your account can read.

Everything else is there.

## Building it

Generate the C first ([README](../README.md#build)). On Linux, with the packages SDL needs for a build:

```sh
cmake -S . -B build-linux-x64 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux-x64 -j 8
DEFAULT_CONFIG=<config.default.ini of a Windows release> scripts/package_linux.sh
```

On another system add `-DCMAKE_TOOLCHAIN_FILE=cmake/linux_x64_toolchain.cmake`; that file says what it needs. The releases
are made that way, on Windows. `scripts/package_linux.sh` says what it needs for the AppImage.
`.github/workflows/linux.yml` starts a finished release on several distributions, without a ROM.
