# Lag and slowdown

## Slowdown the original has

A frame is late when the game has not finished its work before the next one starts. Measured with
`SNESRECOMP_LAGSTAT=1` ("busy with NMI on") on the native build, 2026-12-22, level 45 party:

| Scenes | Frames | Late | Late with Native Pace everywhere |
|---|---:|---:|---:|
| 30 kinds of battle | 8,617 | 98 (1.1%) | 25 |
| 4 long battles with random commands | 7,473 | 117 (1.6%) | 34 |
| Walking the world map, with battles | 14,012 | 83 (0.6%) | 9 |
| Half of all maps, one after the other | 14,270 | 2 | 0 |

The frame driver is told where the main loop waits (`$C0:0DF0`-`$C0:0E0C`, in `src/game_rtl.c`), because that loop
writes its slot counter `$39` on every pass and would otherwise look busy.

## "Smooth battles" (Native Pace), off by default

When the game is not done at the end of a frame, snesrecomp's Native Pace lets it finish without counting the time, so
the picture and the sound never see the delay. "Smooth battles" uses it while a battle runs, and nowhere else.

Not everywhere, because the game counts on being late in at least one place: when a shop's Sell list opens, that frame
runs late in the original. On time, the list comes up without its "Worm X1 is worth 2" line and ignores the A button
until the cursor moves (`tools/route/lua/check_text_town.lua` finds this). There may be more places like it, in battles
too, so the option starts switched off. With it, everything the game counts in frames, such as its random numbers, runs
differently from the original after a frame that used to be late.

With Native Pace on everywhere, 12 scenarios of 121,239 frames ran to the end with 0 dispatch misses and no crash.
It needs snesrecomp `09a39c17` or later: before it, a task going to sleep during such a pause crashed this game.

## Stutter: how long a frame takes to produce

`BOF2_COST_LOG` (test builds) times the emulation of every frame. Two runs each, the faster time per frame counts, with
other work running on the same PC. A frame has 16.6 ms.

| Scenes | Frames | Typical | 99% under | Slowest |
|---|---:|---:|---:|---:|
| 4 long battles | 7,473 | 1.4 ms | 3.8 ms | 4.5 ms |
| 30 kinds of battle | 8,617 | 1.4 ms | 4.4 ms | 7.5 ms |
| World map, with battles | 14,012 | 1.4 ms | 4.4 ms | 9.9 ms |
| Shops | 2,691 | 1.3 ms | 2.4 ms | 4.2 ms |

Interpreter and native side by side on the same build (`SNESRECOMP_LLE_BOUNCE=0` interprets everything): shops 1.34 ms
against 1.19 ms on average, menus 1.42 against 1.20; the slowest 1% of frames drop by 20 to 30%. Most of a frame's
time is picture and sound, which native code does not touch.

The sound driver recompiler (snesrecomp `docs/SPC_RECOMP.md`) is not used: it has to be built from the game's own data,
so it cannot be shipped, and Breath of Fire 1 gained about 7% from it. With this much time to spare no player would
notice. Drawing with the graphics card and long play on a real screen are not measured here.

## Sound

50 seconds from power-on at normal speed with SDL's dummy audio device (`SNESRECOMP_AUDIO_STATS`): 1,595,026 samples
played, 0 underflows, 0 dropped. A real sound card is not measured here.
