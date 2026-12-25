# Lifetime stats and speedrun timer

Both are off at first start and only watch the game: they never change its memory. Rows: the launcher's page Stats and
timer, and STATS AND TIMER in the Esc menu. Keys in `config.ini` `[Gameplay]`:

| Key | Values |
|---|---|
| `Stats` | 0 off, 1 on |
| `Timer` | 0 off, 1 real time, 2 game time, 3 both |
| `TimerStart` | 0 a new game, 1 any save file |
| `TimerSplits` | 0 all bosses, 1 your own list |
| `TimerCorner` | 0 top right, 1 top left, 2 bottom right, 3 bottom left, 4 hidden |

## Lifetime stats

Battles, won, fled and lost, enemies defeated (by kind), the biggest hit given and taken, knock-outs, fish, steps,
zenny and EXP won, and play time. SHOW STATS in the Esc menu shows this save beside everything ever played.

The numbers of a save belong to it as of its last in-game save, so going back to an older save brings back its numbers,
as it does its zenny. The totals for all play never go back. Save states and rewind count nothing twice. The first
battle against Barubary cannot be won, so it is not counted as lost. Steps are those the player walks, not a scene's.

The file is `save.stats` beside the save file, plain text, with the one before as `save.stats.bak`: each language, seed
of the randomizer and Archipelago room has its own. It is written after each battle
and in-game save, once a minute, and when the game closes. Counting starts when the option is switched on.

## Speedrun timer

Game time counts frames (60.0988 a second), slowdown and loading included; it stops while the Esc menu is open. Real
time does not stop. A run starts on the first map after a new game, or after any save file with `TimerStart=1`. A
console reset is part of a run. A save state or rewind turns it into practice, which sets no record.

Each boss won is a split, in any order, and the last battle ends the run. The box shows the last split and how far
ahead of (green) or behind (red) your best run it was. In the `speedrun` folder:

- `splits.example.json`: the built-in list, to copy to `splits.json` and edit. `"boss:4A"` is a story battle won,
  `"map:0D1"` a map entered (both numbers in hexadecimal). With `"ordered": true` the list is followed in order.
- `current.json`: this run, written at each split.
- `pb.json`: your best run and the shortest time for each segment, in frames.

## How it works

`src/bof2_lifetime.c` compares the game's memory with the frame before. Addresses are at the top of that file. Hooks at
`$C0:38CA`, `38F0`, `397C` and `24A3` tell which save file is read, written, erased and begun, and `$C3:56C9` when a
fish goes into the bag; they are armed only while the stats or the timer are on. Other features can listen to what it
sees with `Bof2StatsListen` (battle start and end, enemy seen and defeated, map changed, play begun).

`tools/route/lua/check_stats.lua` tests it. `BOF2_STATS_LOG=1` prints each event.
