# The robot player

Plays Breath of Fire II by itself, hidden, silent and about 12 times as fast as a person, to find bugs in this port. It uses
the pad only and knows where it is from the game's memory; it does not look at pictures. A picture and a save state are made
only when something looks wrong.

It needs a build with the Lua bridge and the test tools (`BOF2_LUA_BRIDGE`, tools/playtest/README.md). Nothing of it is in a release.

    python tools/robot/robot.py --exe build-lua/BreathOfFire2SNESRecomp.exe --rom ROM --work DIR --setup original --start new tools/robot/story/*.lua

`DIR` holds saves, pictures and dialogue, which are game data: keep it outside the repo.

| File | What |
|---|---|
| `robot.py` | starts the game in one of the setups, runs the story goal by goal, repeats a failed one, collects the report |
| `player.lua` | the player: walking, doors, travel between maps, talking, choices, shops, inns, party, battles, searching a dungeon |
| `watch.lua` | looks for trouble in every frame: black or frozen picture, blank widescreen sides, impossible numbers |
| `survey.lua` | loads every map once and writes the road atlas (which doors can be reached from where); run once per work folder |
| `story/*.lua` | the story as goals: a name, how to tell that it is done, and what to do |

**Setups** (`--setup`): `original`, `everything` (all comforts, 32:9), `wide`, `rules` (all Definitive Edition rules), `randomizer`,
`ryusui`, `definitive`, `spanish`, `portuguese`, `german`, `gba`. Translations and GBA art come from the tester's own files.

**Learning.** What it finds out goes to `DIR/memory.json` and is there in the next run: shopkeepers and innkeepers, the best time
for each goal, what failed. A failed goal starts again from its beginning: first more careful, then stronger, last by looking round
by itself. `--fast` learns the way without random battles and with a strong party; the honest run comes after.

**Orders.** `--live --name N` keeps the game open; `robot.py --work DIR --ask N "lua"` gives it one order and prints what happened and
every line of dialogue. `draw(14)` draws the neighbourhood as text.

**Before the first run:** `--start SAVE --survey 0/4`, `1/4`, `2/4`, `3/4`.
