# Smooth motion

The game draws 60 pictures a second. On a screen that shows more (75, 120, 144, 240 Hz, or a variable refresh rate),
**Smooth motion** draws pictures between them in which the map and the characters have moved part of the way. Off at
first start: launcher, page Display; Esc menu, GAME, PICTURE. `config.ini`: `[Gameplay]` `SmoothMotion` = 0 or 1.

- Nothing is blended or guessed. An in-between picture shows the newest picture's own content, moved.
- It costs one frame of input lag (17 ms). **Run-ahead frames** = 1 (launcher, page Performance) takes it away.
- On a 60 Hz screen, with a shader, or while fast-forwarding it does nothing.
- Works with widescreen, running, doors, scrolling text, battles and fades. A door, a menu opening or a battle
  starting is a cut: nothing slides across it.
- Fighters in battle mostly hop in place, 8 pixels at once, so battles gain less than walking does.
- Translations with their own program code: off, not tested there.

## How it works (`src/bof2_motion.c`)

The toolkit keeps the last shown fields as records and can draw one again with other scroll values and sprite places
(`snesrecomp/docs/SMOOTH_MOTION.md`). For a picture at `alpha` between frames N-1 and N, everything that moved is put
back by `(1 - alpha)` of its last step, at 1/2 to 1/4 of a pixel.

- **Layers:** line by line, from the scroll registers. Steps are measured modulo the size of the tile map, so a
  pattern that starts over still moves one way.
- **Sprites:** two hooks that only read (`$C0:5954`, `$C0:5862`) note which object drew which sprites. A sprite moves
  by its object's step on the screen.
- A step of more than 16 pixels is not motion.
- The game has no Mode 7 pictures.

## Measured

`BOF2_MOTION_TEST=<dir>` in a test build draws every shown picture again at alpha 1 and compares it with the original
dot by dot; with `BOF2_MOTION_HZ`, `_FROM` and `_TO` it also writes the pictures a screen of that rate would get.

| Walking on the world map, 1 pixel a frame | Movement from picture to picture |
|---|---|
| 240 Hz (32:9) | 0.25 pixels, every time |
| 144 Hz | 1/3 pixel, now and then 2/3 (0.417 on average) |
| 120 Hz | 0.5 pixels, every time |
| 75 Hz (32:9) | 0.75 pixels, every fourth or fifth time 1 |

About 12,000 fields in towns, on the world map, in caves, menus, dialogue and battles, in 4:3 and 32:9, were redrawn at
alpha 1: all identical to the game's picture. One in-between took 0.3 ms in 4:3 and up to 3.1 ms in 32:9.
No screen faster than 75 Hz was available, so how it looks at 120 Hz and more has not been seen.

In a real window (hidden, 75 Hz) every one of 1,060 refreshes got its own picture, with run-ahead 0 and 1.

What this port paints on the finished picture (enemy HP, shop notes, the GBA battle screen) is not in the toolkit's
record. `Bof2MotionBeforePanels` and `Bof2MotionAfterPanels` find its pixels, and every in-between gets them on top.
