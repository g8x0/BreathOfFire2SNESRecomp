# Pictures of the Game Boy Advance version

Off by default. Nothing of the GBA version comes with this port: the pictures are read from the player's own file at
every start, into memory. Only the file's path is saved.

| File | Accepted |
|---|---|
| GBA ROM | Breath of Fire II (USA), 4 MiB, code `AB2E`, SHA-256 `ea3b2e4c8d0d8bc9ff2f3eff7b62cc94d914764e5de3a3256a93366a5970a821` |
| Portrait patch | GBA Portraits 1.2 by GoodLuckTrying: the USA `.ips` (CRC-32 `d9872a08`), or the zip with it inside |

Rows: the launcher's **GBA version** page and Esc, GBA VERSION. A wrong file is refused with the reason, and the game
keeps the SNES pictures. With both files set, the ROM is used.

## Portraits (`src/bof2_gba.c`)

The faces of all nine members, the shaman forms, the half-changed members and the young hero, wherever the game shows a
face. They go into the loaded cartridge image in place of the SNES ones, so the game draws them itself.

| | SNES ROM | GBA ROM |
|---|---|---|
| 18 faces, 32x32 | `$1DAD7E`, packed, 9213 bytes | `$384DB0`, 512 bytes each |
| Their palettes | `$86F80` (4) and `$874E0` (14) | `$387DB0`, 32 bytes each |
| Four half-changed members, palettes only | `$88E60` | faces 20 to 23 |
| Young hero | `$1E2B38`, not packed | face 9 |

Both games list the forms in the same order (SNES `$81:8EE5`), so each face has a certain partner. The young hero uses
the grown one's palette on the SNES; the GBA picture gets the nearest of those colours.

## Battle screen (`src/bof2_gbaui.c`)

Row **Battle screen** (Esc: BATTLE SCREEN), key `BattleUi`. Needs the ROM. Only the picture changes: the SNES game keeps
its own windows and steps, this file reads them from the BG3 map and draws the same things the GBA's way.

| On the SNES | With the GBA look |
|---|---|
| Party box at the bottom | four panels with face, HP and AP; the chosen ally's panel moves up |
| Commands beside the party | the acting member's face, name and level, and the command window, over the battle |
| L and R (Swch, Def.) | FORM and DFND beside the commands |
| Spells and items at the bottom | the same list over the battle |
| Enemies' names with gauges | the names in the empty band above the panels, a gauge under the chosen enemy |
| The enemy being hit | its name and gauge in that band |
| Short messages | in that band |
| Help, names of attacks | same place, the GBA's frame and letters |

An enemy that hides its HP shows the GBA's "?". With ENEMY HP on, those bars are used instead of the GBA's.

Not the GBA's: the band above the panels (the SNES picture is 64 lines higher), and the game's own words in lists.
Letters the GBA's font lacks keep the SNES shape. The windows change as fast as the SNES game changes them.

| In the GBA ROM | Place |
|---|---|
| Panels, windows, enemy gauge | `$38EBDC`, `$38E8FC`, `$38FD5C`, palettes 32 bytes before each |
| Half faces for the panels | `$3835B0`, 256 bytes each |
| Bold and thin letters, packed | `$3793E0`, `$379920` |

## Colours

**GBA colours**: Corrected runs the palettes through the GBA screen correction of libretro's `gba-color` shader
(Pokefan531 and hunterk, public domain). A patch keeps the colours its author chose.

Credit: GoodLuckTrying made the portrait patch, with Zarby89 (packing) and abyssonym (palettes). The patch showed which
places in the SNES ROM hold the faces.

Checks: `tools/route/lua/check_gba.lua`, `check_gbaui.lua`.
