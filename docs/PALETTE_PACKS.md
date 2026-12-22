# Palette packs

A palette pack gives characters, enemies or anything else in the game other colours. Only the picture changes: the
game, its saves, save states, rewind and achievements never see it. No pack comes with the game. Packs are made by
people, by hand; please do not make them with image generators. If you share one, say who made it.

## Using a pack

1. In the launcher, page **Display**, choose the pack at **Add a palette pack** (its `.txt`, or the `.zip` it came in) or
   a whole folder at **Add a folder of palette packs**, and press Apply. A single pack is switched on at once.
2. Change packs at **Palette pack** there, or in the game: Esc, GAME, PICTURE, **PALETTE PACK**, which applies at once.
   Packs added while the game runs are listed at its next start.

`config.ini`: `[Gameplay]` `PalettePack` = `off` or the pack's file name without `.txt`.

## Making a pack

1. Go where the character, enemy or dragon is on screen and choose Esc, GAME, PICTURE, **SAVE PALETTES**. It writes
   `packs/palettes-1.txt` (then 2, 3, ...) in the game's folder: the 16 palettes in use, what each is drawn with, and the
   line to copy. In battle it names the enemy.
2. Copy the lines you want to a new `.txt` file in the same folder, take away the `#`, and change colours.
3. Restart the game and choose the pack.

A character has other palettes in the field, in battle and in each fusion, and a dragon has its own: save once in each
place and put all lines in one pack.

```
name: Green Ryu
author: your name
slot any 1A2B3C4D  -    -    -    -    1AE0 1240 0DA0 -    -    -    -    -    -    -    -    -
```

| Part | Meaning |
|---|---|
| `slot` | Where the palette is: 0 to 7 backgrounds, 8 to 15 sprites, or `any` sprite slot. The game does not always put a character in the same one, so `any` is right for characters and enemies |
| hash | Made from the 16 original colours, so a line only changes the palette it was made for |
| 16 colours | Four hex digits, `0000` to `7FFF` (5 bits each for blue, green, red, from the top), or `-` to keep the game's own. The first one of a sprite is transparent |

Lines that begin with `#`, `name:` or `author:` are not used by the game. A pack holds up to 512 palettes; 63 packs fit
in the folder. The hash is FNV-1a (32 bits) over the colours as 32 bytes, low byte first, top bit clear.

Where the game itself changes the colours (a flash, a tint at night, a target blinking), the palette is another one for
that moment and shows as the game draws it, unless the pack has a line for it too.

`tools/route/lua/check_palette.lua` checks packs in the field and in battle. Code: `src/bof2_palette.c`.
