# Field Guide

A notebook that fills in as you play: maps of the rooms you walked, the world map, the monsters you fought, what your
shamans can do, who can live in your town, and your own notes. It is off until you turn it on, and it changes nothing
in the game.

Turn on **Keep the Field Guide** (Companion, page Field Guide, or Esc, FIELD GUIDE). Then press **M** or **R3** while
you walk. The game waits while it is open. The rows are on the same two pages:

| Row | `config.ini` | Values |
|---|---|---|
| Keep the Field Guide | `[Gameplay] FieldGuide` | 0 off, 1 on |
| Key | `[Gameplay] GuideKey` | 0 M, 1 N, 2 G, 3 J, 4 K, 5 none |
| Controller button (Companion only) | `[Controller] Action1Pad` | 0 none, 8 L3, 9 R3, 17 to 20 paddles |
| Monster details | `[Gameplay] GuideMonsters` | 0 once beaten, 1 once met |
| Spoilers | `[Gameplay] GuideSpoilers` | 0 off, 1 on |
| Missable notices | `[Gameplay] MissableNotices` | 0 off, 1 on |
| Map window | `[Gameplay] GuideWindow` | 0 off, 1 on |

## In the guide

L and R (or Tab) turn the page. The other buttons are named at the bottom. B, Esc or the guide's own key closes it. A
mouse works too: click a page or a line, drag the map, turn the wheel to zoom.

- **Map.** Only what was on the screen while you were there, on every screen shape alike. White squares are ways you have
  not taken, blue ones you have. Chests are open or closed. A lists the places you have been to.
- **World.** The world map you have seen, with its places. A place gets its name when you have been there.
- **Monsters.** Strength, EXP, zenny, weak spots, what it drops and how often, and where you can meet it. "World map,
  near ..." names the nearest place you know. Bosses count as story battles.
- **Shamans.** For each of your fighters, what your shamans would change: looks and six stats, worked out from the
  stats now. The game fixes a bonus when you unite, so uniting again at a higher level can give more; the page says so.
  It also says when a shaman would leave somebody else, and that the luck bonus is lost unless "Shamans change luck"
  (docs/FIXES.md) is on.
- **Town.** The six houses and who can live in each. You see the people you have met; Spoilers shows all of them, where
  they wait, what they do and what they sell. A house takes one person for good, so the page lists who you give up.
- **Notes.** Press X on a map to put a flag where you stand, or under the cross after you moved the map, and choose
  what it is for: "Come back later", "Closed door", "Chest out of reach" and so on. 64 notes at most.

**Missable notices** shows one line when you enter a place where somebody could still move to your town. It is the one
thing in the game's data that is certain to be lost by a choice. It works without the guide.

**Map window** shows the guide beside the game and follows you. In it, Tab turns the page, Y zooms, the arrow keys move
and Home follows you again.

## Where it is kept

Beside the save, in `saves/save.srm.fieldguide`, one record for each of the three save slots. It is written when you
save at a Dragon God statue and read when you load. A copy of the last file is kept as `.bak` and is used if the file
is damaged (it carries a checksum). Copying a slot in the game copies its record. If you played with the guide off for a while, the record that
fits the chests you have opened is used.

Save states and rewind carry the record too, so going back also takes back what you had not seen yet. States from
before you turned the guide on still load.

The guide works in the original and in every supported translation. Its own names for monsters and items stay the original English ones.

## How it works

- `src/bof2_gamedata.c` reads the ROM at run time: names, chests, doors, enemies, formations, shops, map pictures
  (blocks, groups, cells, tiles, palettes) and the menu's font and window. No name, number or picture is in this
  repository. The colours follow the window colour chosen in the game.
- `src/bof2_fieldguide.c` keeps the record. It looks once per real frame, at the field (`$0C99` map, `$0E53`/`$0E55`
  camera) and at the six enemy blocks of a battle (`$1400`). An enemy counts as beaten when its HP reach 0. Three hooks,
  armed only while it is on, note that a slot was loaded (`$C0:38CA`), saved (`$C0:38F0`) or that a new game began
  (`$C0:0286`). Nothing is written to the game's memory.
- `src/bof2_guide_town.c` has the flags of the town's people, from their own scripts: 50-55 for the houses, 58-72 for
  the people, at `$7E:55E0`.
- `src/bof2_fieldguide_ui.c` draws the pages.

Rules read from the code: elements at `$C2:4DF3`; drops at `$C0:E21C`, where a random byte under the limit gives an item
and the rare one when its low two bits are 0; shaman bonuses at `$C3:E40D`, a share of 256 of each stat.

## Checking

With the Lua build and `luaroute.py`: `check_guide.lua` from a late state. `check_guide_save.lua` from the 6_menu state
with `BOF2_OPTIONS=FieldGuide=1` and an empty data folder, then `8_load.lua check_guide_load.lua` in the same folder.
`game.command("guide", "panel 512 RR out.ppm")` draws the panel after pressing buttons.
