# Breath of Fire II Companion

The game's launcher, built on the shared Companion Launcher packages (0.20.0). It changes the
game's own files beside the executable and nothing else.

| Page | What it does | Game file |
|---|---|---|
| Play | Checks the ROM is the USA one, then starts the game | — |
| Game | Your ROM (read, never copied or changed), the game folder, resume, fast-forward speed, rewind | launcher settings, `config.ini` |
| Display, Filters | Window, scale, pixel shape, borders, HD Mode 7, smoothing, shader, colour filter | `config.ini` |
| Performance | Renderer, vertical sync, frame pacing, run-ahead, frame rate display | `config.ini` |
| Audio | Sound, volume, stereo or mono, sample rate, buffer | `config.ini` |
| Input | Controller and keyboard on or off, which controller plays, the rewind and settings buttons | `config.ini` |
| Keyboard | The keys for the SNES buttons | `keybinds.ini` |
| Hotkeys, Save states | Keys for the in-game settings, pause, rewind, screenshots, save-state slots and so on | `config.ini` `[KeyMap]` |
| Controller | Pad buttons and stick deadzone | `config.ini` `[GamepadMap]`, `[Controller]` |
| RetroAchievements | Sign in, on/off, progress (Casual mode only) | `retroachievements.token`, `config.ini` |
| Saves | Back up and restore | `saves/` |
| Language | Checks a translation patch, alone or in its .zip or .7z, and chooses the language (docs/LANGUAGES.md) | `languages/`, `config.ini` `[Language]` |
| Updates | New versions from this repository's GitHub releases | — |

Only keys the game reads are written, and only when they changed; comments, order and unknown
keys in `config.ini` stay as they were. If the game has not made its `config.ini` yet, the
launcher writes a complete one. Settings are refused while the game is running, because the
game saves its own settings when it closes.

A ROM with a 512-byte copier header is accepted, as the game accepts it. Any other file is
refused with the reason.

The Controller page lists and tests pads through `SDL3.dll` beside the game, and so does
"Which controller" on the Input page. Without that file the buttons can still be changed, but
no connected controller is shown.

The logo (`docs/images/logo.png`) is built into the launcher, and its colours come from it (`KeyArt.cs`).

## Adding a setting

Add one line to `Fields` in `NativeConfig.cs`, for example:

```csharp
Bool("play.example", "Gameplay", "Label", "Gameplay", "KeyInConfigIni", false, "What it does."),
```

The arguments are the row's id, its page, its label, the `config.ini` section and key, the
default, and the help text. `Choice`, `Int` and `Hotkey` work the same way. A new page name
makes a new page, placed where its first line stands. The tests check every row by themselves.

## Build

The packages come from a local feed: by default `../../CompanionLauncher/packages`,
a Companion Launcher checkout beside this repository (see `nuget.config`).

```sh
cd launcher
dotnet build -c Release
```

`Breath of Fire II Companion.exe` finds the game in its own folder or a folder above
it; `--game <folder>` opens on another copy.

To publish it into a release folder:

```sh
dotnet publish launcher/Game.Companion.csproj -c Release -o <folder> --nologo -v quiet -p:DebugType=none
```

## Linux

`desktop/` is the same launcher for Linux, on the kit's Avalonia window. It shares every `.cs` file of this folder.
`scripts/package_linux.sh` publishes it with .NET inside, next to the built game. It also builds and runs on Windows.

## Android

`android/` is the same launcher as an Android app, with the game inside it. It shares every `.cs` file of this folder;
`HostPlatform.cs` lists the rows and tools a phone does not show. `android/java` holds the game's screen and its touch
buttons (`TouchLayout.java`: where they are, when they show and what they say). `scripts/package_android.sh` builds the
APK around a finished `libmain.so`. The app icon is `assets/icons/bof2-game.png`, 272 pixels wide, in the middle of an
empty 432-pixel square.

The touch layout has its own test, which needs only a JDK (from the repository's folder):

```sh
javac -d <empty folder> launcher/android/java/TouchLayout.java launcher/android/tests/TouchLayoutTest.java
java -ea -cp <empty folder> org.breathoffire2.companion.TouchLayoutTest
```

## Tests

```sh
cd launcher/tests
dotnet run -c Release
```

Runs on temporary game folders with synthetic files only: every row's round trip, refusals,
controller export, updates (with no release, and a made-up one) and text contrast. Three optional
variables add checks against your own files, which are read in place and never copied:

- `BOF2_ROM`: your USA ROM. ROM check, the achievements game and its hash, the launch command.
- `BOF2_EXE`: the built game. It is started hidden and silent for 60 frames, with a fresh
  `config.ini` and with the rows changed, and must accept every line.
- `BOF2_DEFINITIVE`: the Definitive Edition's download, `.7z`. The Tools button finds and adds it.
- `BOF2_PATCHES`: a folder with translation patches. Each is added from a zip and must be recognised.

`"Breath of Fire II Companion.exe" --game <folder> --smoke-test <new folder>` renders
every page to PNG.
