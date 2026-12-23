# Third-party software in the release

Thank you to everyone below. The full texts are in the `licenses` folder of the download and in
`assets/shaders/_licenses`.

| Part | Used for | Licence |
|---|---|---|
| [snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp) by mstan and contributors ([fork](https://github.com/rages4calm/snesrecomp)) | the framework the game is built on | PolyForm Noncommercial 1.0.0 |
| snesrev's [zelda3](https://github.com/snesrev/zelda3) and [smw](https://github.com/snesrev/smw), and LakeSnes by elzo_d | SNES hardware in the framework | MIT |
| [ares](https://github.com/ares-emulator/ares) | coprocessor code in the framework (this game has none) | ISC |
| Recomp shared cores (audio, diagnostics, input, mods, persistence, presentation) | host parts of the framework | MIT; one file PolyForm Noncommercial 1.0.0 |
| PSXRecomp screen colour models | colour filters | MIT or Apache 2.0; PolyForm Noncommercial 1.0.0 |
| [SDL3](https://github.com/libsdl-org/SDL) | window, input and sound; also `SDL3.dll` for the launcher | zlib |
| [rcheevos](https://github.com/RetroAchievements/rcheevos) | RetroAchievements | MIT |
| [zlib](https://zlib.net) | compression | zlib |
| [curl](https://curl.se) (libcurl) | the connection to an Archipelago server | curl licence (MIT style) |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6 | secure connections on Linux and Android | Apache 2.0 or GPL 2 or later |
| [yyjson](https://github.com/ibireme/yyjson) | Archipelago messages | MIT |
| [stb_image](https://github.com/nothings/stb) | reading pictures | public domain or MIT |
| [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (mingw-w64, libc++, compiler-rt, winpthreads) | compiler runtime (Windows) | Apache 2.0 with LLVM exception, MIT, Zope and others |
| GCC's libgcc and libstdc++ | compiler runtime (Linux) | GPL 3 with the GCC Runtime Library Exception |
| [AppImage type 2 runtime](https://github.com/AppImage/type2-runtime) | starts the AppImage (Linux) | MIT |
| [librashader](https://github.com/SnowflakePowered/librashader) 0.12.0, `librashader.dll`, unchanged | runs the slang shaders | MPL 2.0; the source is at the link |
| [slang-shaders](https://github.com/libretro/slang-shaders): CRT-Royale, crt-guest-advanced, crt-geom, crt-easymode, ScaleFX, Blargg NTSC | shaders, shipped as source | GPL 2 or later, MIT and others; stated in each file |
| HQx and xBRZ shaders | shaders, shipped as source | LGPL 2.1; GPL 3 |
| Companion Launcher | the launcher's shared code | MIT |

**Archipelago** is not in the download. The world file `archipelago/bof2.apworld` is ours; the multiworld itself is made by
the [Archipelago](https://github.com/ArchipelagoMW/Archipelago) team.

**Ryusui's English translation** 1.2b, copyright 2009 Watercrown Productions, by Ryusui and d4s, is in `languages/`: the patch and its
`Readme.txt`, both unchanged. The readme says: "This patch is not to be distributed without this readme attached; otherwise, distribute
it however you like." It is not covered by this project's licence, and it is not in the source repository.

**Other translations** are not in the download; the game reads the patch you add. Thank you to their authors: Vegetal Gibber and
CHRoNo of Vegetal Translations (Spanish), Dindo, denim, Taihen, Saty and Venom Snake (Brazilian
Portuguese), and d4s, Bredator, Reaper84, Flobo and Hydr0x of Team BOF2 (German).

**[BreathOfFire2-Disassembly](https://github.com/rages4calm/BreathOfFire2-Disassembly)** (GPL 3.0) is not in the download. It was the
research reference for where things are in the original program; none of its files are copied here.

**Breath of Fire II Definitive Edition** by ThegreatBen, with chillyfeez, Nitrodon, Colmines92 and Ryusui, is not in the download. The Definitive switches follow its rules, numbers and
names; their code was written new. The game can also play the whole hack from the patch you download. **GBA Portraits** by GoodLuckTrying, with Zarby89 and abyssonym, is not in the download either; the
game can read the patch you add.

The launcher runs on Microsoft's .NET 8 Desktop Runtime, which is not in the Windows download. The Linux
download carries .NET 10 itself (MIT), the Android app .NET for Android (MIT), and both [Avalonia](https://github.com/AvaloniaUI/Avalonia) (MIT) with SkiaSharp and HarfBuzz (MIT),
the Inter font (SIL OFL 1.1), and the Android app AndroidX and Kotlin (Apache 2.0).

None of these cover the game. Breath of Fire II is © Capcom, and no part of it is in this repository or the download.
