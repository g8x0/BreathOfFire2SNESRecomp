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

`lua/bof2.lua` is the library: memory addresses, a walker that reads the map's own terrain and door
tables, and helpers for talking and fighting. Things that are easy to get wrong:

- Movement is four-way, about 16 frames a tile.
- Ryu only turns by walking. Pressing towards something solid does not turn him.
- Some obstacles need a conversation first: the grass at the village's mountain door can only be
  cut after a villager has mentioned the mountain.

Checkpoints, saves and pictures hold game data. Keep them out of the repo.
