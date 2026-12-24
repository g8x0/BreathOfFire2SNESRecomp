# Test route

Plays the game from power-on by reading its memory, not by replaying fixed inputs, so it keeps
working when timing changes. It runs without a window or sound.

Needs a Lua build and your own Breath of Fire II (USA) ROM:

```sh
cmake -S . -B build-lua -G Ninja -DSNESRECOMP_ENABLE_LUA=ON
cmake --build build-lua -j 8
```

Then, from the repo root, with `<dir>` a scratch folder outside the repo:

```sh
L=tools/route/lua
# power-on to a save in HomeTown
python $L/luaroute.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom <rom> --data <dir>/data --checkpoints <dir>/cp $L/[1-7]*.lua
# a second process: load that save
python $L/luaroute.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom <rom> --data <dir>/data $L/8_load.lua
```

The first run needs an empty data folder. `--state <dir>/cp/<segment>.sav` starts from a checkpoint.
`tools/gates/boot_title.sh <rom> <dir>` is the short boot check.

| Segment | What it proves |
|---|---|
| `1_newgame` | title, file menu, name entry, options, first control |
| `2_field` | walking, doors, a stairway, talking, cutting grass |
| `3_battle` | the first battle, won, with its reward |
| `4a_bow`, `4b_cave` | the prologue's scenes, the world map, the battle that must be lost, ten years later |
| `5_shop` | buying an item: price, purse and bag |
| `6_menu` | the field menu opens and closes |
| `7_save` | saving at the Dragon God statue |
| `8_load` | the save loads in a new process with the same hero, purse and bag |

## Checks for the options

Each starts from the `7_save` checkpoint and needs a build with `-DBOF2_TEST_TOOLS=ON`. `BOF2_OPTIONS="Run=2,TextSpeed=1"`
in the environment sets options for a run, such as the whole route.

| Script | Option |
|---|---|
| `check_text`, `check_text_town` | text speed: pages and choices; selling, the inn, using an item |
| `check_run` | run; put a script with `FOUR = true` before it for four members |
| `0_own_intro` | before `1_newgame` or `8_load` in a translation with its own code; `check_lang.py` is beside this file |
| `text_pages` | a picture of each text page at one speed; `text_pages.py` beside this file compares the speeds |
| `check_battles` | random battles |
| `check_charms` | Scarf and Collar, and Smoke; from a late save state with four members |
| `check_battlespeed.py` (beside this file) | battle speed: the same battle at 1x and 4x in real time, memory and music compared |
| `check_rewards` | experience and zenny |
| `check_enemyhp` | a gauge under every enemy: all 256 random formations and the scripted battles |
| `check_gba` | GBA portraits; needs `GBA_ROM` and `PORTRAIT_PATCH` set to the tester's own files |
| `check_gbaui` | the GBA battle screen: every window, a whole fight, the random battles; needs `GBA_ROM` |
| `check_menuinfo` | shop numbers against the game's own stats, descriptions, sorted bag; needs a late save |
| `check_mouse`, `check_mouse_new`, `check_mouse_shop`, `check_mouse_window` | the mouse: menus and a battle, a new game, a shop, window sizes |
| `check_mouse_gba` | the mouse on the GBA battle screen; needs `GBA_ROM` |
| `check_stats`, `check_timer` | lifetime stats and the speedrun timer |
| `check_switches` | mouse, smooth motion, stats and timer on, save, off, load, and the reverse |
| `check_palette`, `_2`, `_3` | palette packs; run `check_palette.py` in the folder above |
| `check_sound_off` | reading and captions change nothing in the game |
| `check_magic` | casts the spells for the two picture options |
| `check_rando` | randomizer: chests and dressers, with `BOF2_RANDO="Enabled=on,Seed=BOF2"` and without |
| `check_gates` | the five key items that open the story, each without and with it; from a late save state |
| `check_ws_camera` | widescreen: the sides fit the middle after battles and menus; from a state in Mt. Rocko (map 26), with `BOF2_WS=32:9` |
| `check_keep_saves` | loading an old save-state slot keeps the newer statue save; run `check_keep_saves.py` beside this file |

Sound is checked by measuring recordings, never by playing: `tools/sound/check_music.py`, `check_jukebox.py`,
`check_fastforward.py` and `check_read.py`. They need numpy and run the Lua scripts `check_music` and `check_read`.

The picture options are judged from logs. For flashing, run once with `BOF2_OPTIONS=ReduceFlashing=0` and once with
`=1`, with `BOF2_FLASH_LOG=<file>`, then `python tools/route/flash_meter.py <file>...`: "over" must be 0. For waves,
`BOF2_OPTIONS=WaveEffects=0 BOF2_WAVE_LOG=1` prints a `[wave]` line in `game.log` for each part held still, and `=2`
also prints what was left alone.

`lua/bof2.lua` is the library: memory addresses, a walker that reads the map's own terrain and door
tables, and helpers for talking and fighting. Things that are easy to get wrong:

- Movement is four-way, about 16 frames a tile.
- Ryu only turns by walking. Pressing towards something solid does not turn him.
- Some obstacles need a conversation first: the grass at the village's mountain door can only be
  cut after a villager has mentioned the mountain.

Checkpoints, saves and pictures hold game data. Keep them out of the repo.
