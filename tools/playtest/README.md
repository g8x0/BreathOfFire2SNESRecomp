# Test tools

For developers only. They put the game where a test needs it: any map, any battle, any party. A player
build contains none of this: the Lua bridge and `BOF2_TEST_TOOLS` are both off by default, there is no
menu row, key or file that turns them on, and the release zip never includes this folder.

```sh
cmake -S . -B build-lua -G Ninja -DSNESRECOMP_ENABLE_LUA=ON -DBOF2_TEST_TOOLS=ON
cmake --build build-lua -j 8
```

`lab.py` does the actions in the order given, without a window or sound:

```sh
python tools/playtest/lab.py --rom <rom> --state <s.sav> --out <dir> \
  --party Ryu,Rand,Katt,Nina --level 30 --map 23 --battle 24 --shot battle
```

| Action | What it does |
|---|---|
| `--map 2A[,X,Y[,F]]` | go to a map (hex); without X, Y where a door would put you. F: 0 up, 1 right, 2 down, 3 left |
| `--battle 24` | fight an enemy group (hex, 00-FF), on any map |
| `--party Ryu,Nina` | one to four of Ryu, Bow, Rand, Katt, Nina, Jean, Sten, Spar, Bleu |
| `--level 30` | raise the party named before it (or Ryu) with the game's own growth tables. Never lowers |
| `--item 01:9`, `--zenny 500`, `--heal` | items by id (hex) and count, money, full health |
| `--no-encounters` | no random battles while the script walks |
| `--menu`, `--wait 60`, `--lua FILE` | open the menu; wait; run your own steps |
| `--shot NAME`, `--save NAME` | a picture (PNG) or a save state in `<dir>`. `--gpu` draws through the graphics card in a hidden window |
| `--play` | opens the game at that point for a person. In it, **B** marks a spot |

A mark is a save state, a picture, the three seconds before it and a line with map and position in `<dir>/data/diagnostics`.
**N** adds a note to the last mark, **comma** copies a report about it. All of it is `src/bof2_playtest.c`, which is off unless a
file `diagnostics/on.txt` is beside the exe. No release has one: `scripts/check_release.py` refuses it.
`../test/check_playtest.py` tests both.

`update_copy.py ZIP FOLDER` unpacks a release into a playtester's own copy: it keeps settings, saves and marks, keeps the last exe
as a backup, and switches the marking keys on there. It stops if the game or the Companion is open.

`--state <dir>/data/diagnostics/mark-….sav` starts from it.

The same actions are Lua functions in `../route/lua/testtools.lua` (`tp`, `battle`, `party`, `set_level`,
`give`, `encounters`), usable in route segments. What they rely on:

- The game keeps the active four as the first four records at `$51E0` and works on copies at `$1040`. A name
  in the party list that is not among them makes the menu loop for ever, so `party()` reorders the records.
- `$0CA8` is the battle's background scene. The enemies come from a table row for the map and a roll; on a
  map without encounters the loader loops for ever. `src/bof2_testtools.c` puts the group in and skips both.
- States, pictures and marks hold game data: keep `<dir>` outside the repo.
