# Widescreen

Off by default. Settings: `config.ini` `[Widescreen]` `Enabled`, `Shape` (fit, 16:9, 21:9, 32:9) and `BattleSides`
(art, blur, black), set from the Companion's Widescreen page or the Esc menu. Code: `src/bof2_widescreen.c`.

## How the game stores a map

- A map is 16x16 blocks of 256x256 pixels. Block numbers: BG1 at `$7E:E000`, BG2 at `$7E:E100`, one byte each, row by
  row. Coordinates wrap at 4096.
- A block is 8x8 groups of four 16x16 cells: a word at `$7E:8000 + (block*64 + column + row*8)*2`.
- A cell's number: low byte at the ROM pointer in `$80`, high byte at `$7E:C000`, both indexed by `group*4 + corner`.
- A cell is four tilemap words at the ROM pointer in `$83`: top left, top right, bottom left, bottom right.
- Doors, cut grass and bridges are eight small pictures laid over the map, listed at `$7E:1300`.
- Camera: `($0D34>>4) - $78 + $0E57`, `($0D36>>4) - $68 + $0E59`; BG2 `$0D3C/$0D3E/$0E5B/$0E5D`. The PPU scroll only
  agrees with it in the lowest three bits, because the tilemap is a ring that starts where the map was entered.
- `$0D20`: bit 1 BG2 is a map too, bit 2 BG2 is one small repeating tilemap, bit 3 a finished one-screen picture.

This reading was compared cell by cell with VRAM on 315 maps.

## What is widened

- **Towns, houses, dungeons, the world map.** Every drawn frame, every visible cell is first compared with VRAM. Only
  a picture that is the map gets sides, and the sides come from the map data above.
- **Rooms.** Most indoor maps hold several rooms with dark empty cells between. The sides show what is connected to the
  picture on screen; other rooms are drawn as empty floor and the people
  in them are not drawn.
- **One circle of light.** In a dark cave the second layer is one light circle inside one plain colour. It does not repeat
  like clouds or water: the sides get the plain colour (`RoomPicture()`, any layer whose whole outer frame is one flat tile).
- **Shaking screens.** A falling rock or an earthquake moves the scroll by 8 pixels and more (`$0E57`, `$0E59`), and work RAM
  is a frame ahead of the picture then. The distance between scroll and camera of the last proven picture decides.
- **Edges.** On 30 maps the ground (grass, water, sky, forest) stops in a straight line where the console's camera
  never comes. There the last columns go on. The list is `kOpen`: which maps, which layers, and where needed the column to
  stop at and the distance after which the pattern repeats; `Period()` finds that distance otherwise. Far backgrounds that
  scroll at another speed go on with their last block.
- **Burnt fields.** Late in the story some fields show BG2 alone. A proven BG2 is enough to widen them.
- **Sliding rooms** (map 192). The end that moves is on BG2, beside a window. Where it reaches the console's edge it goes
  on to its own end (`RoomEnds()`).
- **People and things.** The game drops objects more than 64 pixels off its 256-pixel screen. A hook on that test
  (`$C0:6202`) uses a wider window while sides show. The sprite lists have fixed sizes, so an object only the wider
  window keeps gives way when a list is nearly full. Two more hooks (`$C0:5A47`, `$C0:5B91`) note each sprite's full X.
- **Battles.** All 64 battle grounds are finished pictures exactly 256 pixels wide with nothing past their edges and
  nothing that repeats. ART goes on with the ground's own
  tiles: walls, rims and rivers keep their slope, and nothing is ever mirrored. How each ground goes on was
  worked out ahead of time and looked at (`src/bof2_battle_sides.c`, made by `tools/widescreen/make_sides.py`); the
  toolkit's `ws_picture_extend.h` does it on the spot for a ground that a hack has changed. BLUR shows a blurred
  copy, BLACK shows nothing. On two grounds (2E1, 2E2) flying enemies take the fight to another height and the view travels
  over the whole 64 rows of the map: their sides are made for all of it. Others hold a second and third picture for later in
  the fight (cracked, burning, dry), each with its own entry. Ground 2C4 is one large boss and is always blurred. The box with names and commands, the
  party and the enemies stay where they are.
- **Spells and breath.** They are drawn on BG2, in a tilemap that repeats. The sides show only the copy the console's own
  picture showed (`EffectOpen()`, `EffectProvide()`), so nothing appears twice. A beam or a breath that fills the screen up to its
  edge goes on past it (`EffectEdge()`, `BreathLine()`). An earthquake moves the ground itself to BG2 (`GroundLayers()`).
- **Opening of a battle.** The black wipe starts at the edges of the whole width (`WipeLine()`).

## Lit areas

In places with lit and dark areas the game turns on pseudo hi-res (`$2133` bit 3, only at `$C1:1D80`) and blends map and
light with color math at the same time, so the main screen alone is the finished picture. The port registers a
`draw_frame` that always declines, which makes the host leave its half-pixel surface unbound. With the surface those lines
go through the toolkit's compatibility renderer, which does not ask for the side cells and does not blend the sub screen.

## What stays at the original width

Menus, shops, text windows (BG3), title and story pictures (`$0D20` bit 3), black and loading frames, and any picture
that is not the map. Their sides are black.

## What it changes in the game

Off: nothing. No hook is armed and memory is the same on every frame. On: only the object window. An object that is
awake sooner can also start walking sooner, so memory is not the same as with it off.

## Checking

`tools/widescreen/check.py` (Lua build) goes to every map a door leads to and to all 64 grounds, walks, and compares.
See its first lines. `SNESRECOMP_WS_CENTER=1` makes the engine draw each wide line again at 4:3 and compare the middle.
`BOF2_WS=32:9` and `BOF2_WS_BATTLE=blur` override the settings for a test.
