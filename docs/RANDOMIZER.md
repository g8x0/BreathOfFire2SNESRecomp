# Randomizer

Turn it on in the Companion's **Randomizer** page or in the Esc menu under GAME, **RANDOMIZER**. It shuffles where items
are, for a new game. Every seed can be finished: key items and story items never move.

| Row | `randomizer.ini` key | Values |
|---|---|---|
| Randomizer | `Enabled` | `off`, `on` |
| Seed (launcher only) | `Seed` | any text, up to 64 characters |
| Next start | `NewSeed` | `keep`, or `new`: the game picks a seed, writes it in `Seed` and goes back to `keep` |
| What moves | `Preset` | `standard` (chests and dressers), `chests`, `everything` (adds the sunken chests you fish up), `custom` |
| Dressers, Sunken chests (Custom) | `Hidden`, `Fishing` | `on`, `off` |
| Shops | `Shops` | `off`, `on`: what the shops sell. Each thing keeps its price |
| Enemy drops | `Drops` | `off`, `on`: what enemies leave behind |
| Spoiler file | `Spoiler` | `off`, `on`: writes `spoiler.txt` into the seed's save folder |

A change takes effect the next time the game starts. The start line `[rando] menu rows N of N` in the log shows that every
Esc row fitted.

## Same seed, same game

The same seed with the same choices gives the same game on every PC. Shops and drops have their own random streams, so
turning them on does not change where the chests' items go. The method is at the top of `src/bof2_rando_gen.c`.

Each seed has its own folder, `saves/rando/<hash>/`, with its battery save, its save states and `seed.json`, which holds the
whole placement. The next start reads `seed.json` instead of shuffling again, so changing a row or updating the game never
touches a game that has begun. Normal saves are never used. Achievements are off in a randomized game.

## With other options

- **Archipelago** on: the randomizer stays off and says so.
- **Translations:** text-only ones work. In a translation that changes the game's own program the randomizer is off and says
  why. Its names on screen come from the running game, so they are the translation's.
- **Experience and zenny rates, random battles, smooth battles, widescreen, fixes:** they touch other things and work together.
- **Options that change the same tables** (chests, dressers, shops, drops): they are applied first and the randomizer goes
  last, so the seed decides those tables. Item strengths and prices keep the other option's values.

## What is left out

- **Key items.** They come from the story, not from chests. In Archipelago the five that open the story can move
  ([ARCHIPELAGO.md](ARCHIPELAGO.md)).
- **Places whose item cannot be anything else:** chests in the houses of TownShip, and a few that hold story items.
- **Enemies and bosses**, starting equipment, and the whale watcher's cakes.

## What was proven

The places are in `src/bof2_locations.inc`: 132 chests, 8 sunken chests, 47 dressers and the 5 key items the story hands
over, each with how far the story must be and whether the place can be missed. The game's own numbers are checked against
your ROM at every start; a ROM whose tables differ switches the randomizer off.

- **No key item lies in a chest, dresser or shop**, read from the ROM's tables. So the shuffle cannot block the story.
- **The story is a line with five gates.** Each asks only "is the item in the bag". `tools/route/lua/check_gates.lua` stands
  in front of each one without the item (nothing happens) and with it (the story goes on):

| Key item | Handed over by | Asked for by | Code |
|---|---|---|---|
| D-R-Key | the promoter, Coliseum | the door below the Coliseum | `$C4:44EF`; map 80, `$C6:3C8C` |
| Royal Ring | the Witch's Tower | the scene in map 10B | `$C4:7672`; `$C4:6D8E` |
| Whale Bell | the whale watcher, West Beach | calling the whale at a beach | `$C4:8E6C`; `$C4:22AF` |
| Evidence | Patty's box, Thieves' Tomb | the scene in map 67 | `$C4:BAED`; `$C4:C284` |
| Evrai Rx | the resistance's healer | entering map 129 | `$C4:B8BF`; `$C4:C21C` |

- **What can be missed.** 112 of the 180 places that can move are marked as missable: the place closes for good, or nobody has
  proven that it stays open. In a multiworld they never hold anything a player needs.

A full playthrough of a shuffled game from start to end has not been done.

## Checks

| Check | What it shows |
|---|---|
| `bof2_rando_check <ROM> --seeds 5000` (`cmake --build build --target bof2_rando_check`) | for 16 combinations of the options: nothing lost or doubled, nothing fixed moved, no money in a sunken chest, no shop or drop out of its kind, the same seed twice gives the same game |
| `check_rando.lua` from `7_save` | chests and dressers opened in the game give what the shuffled table says. With `BOF2_RANDO="Enabled=on,Seed=BOF2"` and without |
| `check_gates.lua` from a late save state | the five gates |
