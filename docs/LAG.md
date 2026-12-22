# Lag and slowdown

## Slowdown the original has

A frame is late when the game has not finished its work before the next one starts. Measured with
`SNESRECOMP_LAGSTAT=1` ("busy with NMI on") on the native build, 2026-12-22, level 45 party:

| Scenes | Frames | Late | Late with Native Pace |
|---|---:|---:|---:|
| 30 kinds of battle | 8,617 | 98 (1.1%) | 23 of 9,267 |
| 4 long battles with random commands | 7,473 | 117 (1.6%) | 24 of 10,098 |
| Walking the world map, with battles | 14,012 | 83 (0.6%) | 9 of 14,012 |
| Half of all maps, one after the other | 14,270 | 2 | 0 of 14,268 |

The frame driver is told where the main loop waits (`$C0:0DF0`-`$C0:0E0C`, in `src/game_rtl.c`), because that loop
writes its slot counter `$39` on every pass and would otherwise look busy.

## Native Pace: off, do not turn on yet

snesrecomp's Native Pace removes most late frames, but at the start of some battles it crashes this game: a task that
goes to sleep (`$C0:0E83`) while the clock is held runs the main loop inside itself until a safety limit, then
returns to the wrong place. The log shows `[interp_cap] entry=$C00E83` and `[brk] ... $C3:6B31`. Reported to the
toolkit on 2026-12-22. The battle counts in the last column come from runs that include such a crash, so they only
show the direction. It has no player setting, so nobody can turn it on by accident.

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
