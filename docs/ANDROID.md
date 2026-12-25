# Android

The same game and the same Companion, as an app. You need your own **Breath of Fire II (USA)** SNES ROM, as on Windows.
Nothing of the game is included.

1. Download `breathoffire2-x.y.z-android-arm64.apk` on the phone or tablet and open it. Android asks once to allow
   installing from your browser or file manager. It needs a 64-bit ARM device with Android 8 or newer.
2. Open **Breath of Fire II**, press **Choose your ROM** and pick your `.sfc` or `.smc` file. The app keeps its own copy.
3. Press **Play**.

It can stand beside the first game's app; they share nothing.

## Touch controls

The buttons say what they do and change with the situation: **Talk** on the field becomes **Select** in menus. The stick
is a floating one: put your thumb down near it and push. Hold the phone upright for the game on top and the controls
below, or sideways for the whole screen. An unfolded phone held upright has a layout of its own: the game over the whole
width, and lower, wider controls.

On the opening and the title there is a **START** button. In the original game tapping the picture there does the same.

The **…** button opens the pause panel: settings, save states, rewind, the **Field Guide**, **Change party**, the SNES
Start button, touch options (size, vibration and more) and **Move buttons**, where you drag each button where you want
it. **Settings** there is the same menu as Esc on a computer.

Tap the picture to use the game's own menus: a tap moves the cursor there and chooses. It can be switched off in the
touch options.

The controls fade when unused, and vanish when you press a button on a connected controller; touch the screen to bring
them back.

## Saves and updates

The game saves when you leave the app, so a call or an empty battery costs nothing you had already saved in the game.

**Uninstalling the app deletes its saves.** On the Companion's **Saves** page, *Save a copy elsewhere…* first, and *Add
a backup from a file…* brings them back.

Install a newer APK over the old one; saves and settings stay. If Android refuses, the file is not from this project's
release page.

## When something goes wrong

**In the game:** open the in-game settings and pick **Report a problem**. It saves one zip with a picture, the last seconds of play and a save state, copies
it to Downloads (Android 10 and later) and opens the share menu. Attach it to a new issue on the
[Issues page](https://github.com/rages4calm/BreathOfFire2SNESRecomp/issues/new). Anyone can download it there. Nobody has tried this on a real phone yet.

**After a crash:**

Open the Companion again and press **Tools**, then **Open** beside **Problem report**. Your phone's share menu opens with
the last error, the end of the game's log, the version and the device model. Send it to yourself or paste it into a report
on the [Issues page](https://github.com/rages4calm/BreathOfFire2SNESRecomp/issues). Nothing is sent by itself.

## What is different from Windows

**Picture filters:** the same shaders as on Windows (CRT, LCD, sharp pixels, warm, HQ2x to HQ4x, xBRZ), on the launcher's
Filters page and in the in-game settings. They need OpenGL ES 3; without it the plain picture stays and a message says so.
They are new and have not been tried on a real phone yet. HQ4x and xBRZ are the heaviest.

Not on Android: keyboard and mouse settings, the Field Guide in a window of its own, reading
dialogue aloud (large captions are there), the Companion's jukebox (the one in the in-game settings works), and
installing Breath of Fire II into Archipelago. Joining a room works.

Everything else is there: widescreen, the Definitive switches, translations, music packs, palette packs, the GBA look
from your own copy, the randomizer, RetroAchievements and every cheat.

## Building it

Generate the C first ([README](../README.md#build)), then configure with the Android NDK's toolchain file:

```sh
cmake -S . -B build-android-arm64 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26
cmake --build build-android-arm64 -j 8
DEFAULT_CONFIG=<config.default.ini of a Windows release> scripts/package_android.sh
```

`scripts/package_android.sh` says what it needs and how to sign.
