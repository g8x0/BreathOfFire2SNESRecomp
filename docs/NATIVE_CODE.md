# Native code

How much of the game runs as compiled code instead of in the interpreter, and why the rest does not. The numbers
come from snesrecomp's `tools/gap_bracket.py` over 12 scripted scenarios (210,489 frames): power-on to the first
battle, two more early dungeon stretches, shop, menu, save and reload, 30 kinds of late battle, menus with a
level 45 party, half of all maps, and random battles on the world map.

| Date | Change | Known code native | Time native | Time without waiting |
|---|---|---:|---:|---:|
| 2026-12-22 | Start: only the reset and interrupt code | 0% | 0.04% | |
| 2026-12-22 | Routines that played runs entered (`tools/native/seed.py`) | 81.95% | 49.90% | 57.04% |
| 2026-12-22 | 245 pointer tables and the "sleep" routine declared | 91.97% | 61.32% | 70.11% |
| 2026-12-22 | All 545 pointer tables the analyzer meets (`tools/native/tables.py`) | 97.46% | 66.00% | 75.45% |
| 2026-12-22 | Return widths proven or observed for the last blocked calls (`tools/native/exits.py --captures`) | 99.32% | 69.11% | 79.01% |

"Known code" is what the analyzer or a run has shown to be code, so its share is an upper bound.

## How it is checked

`src/bof2_testtools.c` (test builds only) logs a hash of all 128 KB of work RAM at the start of every frame. An
interpreter-only build and the native build play the same scenarios and `tools/native/compare.py` compares them. Two
things are left out because the game cannot read them back: stack bytes below each task's own stack pointer, where
the interrupt leaves its return address, and `$39`, the main loop's count of tasks while it waits.

Result: every frame that ends with the game at rest is identical, all scenarios end on the same frame number, and no
dispatch was missed. A few hundred frames that end in the middle of a loading or drawing task are caught some
instructions apart and match again within 20 frames.

## Repeating it

1. Play with `SNESRECOMP_TIER2_CAPTURE=1` and `SNESRECOMP_TIER2_MANIFEST=<file>` (any build).
2. `python tools/native/seed.py <rom> <captures>`: routines that were called.
3. `python tools/native/tables.py <rom> <captures> --manifest src/gen/program_manifest.json`: pointer tables.
4. `bash tools/regen.sh --rom <rom>`, then `python -I snesrecomp/tools/compile_list/stack_idioms.py . <rom> --apply`.
5. `python tools/native/exits.py <rom> src/gen/program_manifest.json`: return widths the analyzer could not prove.
6. Repeat 3 to 5 until nothing new is found, build, compare.

## What stays interpreted, and why

Of the interpreted time, 59% is waiting: the main loop until the next frame (`$C0:0DF0`-`$C0:0E0B`) and the sound
upload until the sound chip answers (`$C0:A339`). Without those, 84% of the real work is native. The rest:

- The main loop (`$C0:0D54`) and the task switches (`$C0:0E1D`, `$C0:0E65`, `$C0:0E83`, `$C0:0EF6`): they swap stacks.
  Breath of Fire 1 keeps the same code interpreted. About 20% of what is left.
- Code reached by a jump instead of a call: task bodies, and handlers behind `JMP (table,X)` such as `$C1:3189`. It is
  compiled, but the interpreter enters compiled code only at a call. The toolkit
  measured what changing that would save: at most about 0.04 ms a frame, so it stays as it is.
- The interrupt handler's own body (`$C0:0F88`); the routines it calls are native.
- `$C3:BEE3`, `$C3:BEF3`, `$C3:BF0A`, `$C3:BF18` and their direct callers: they leave bytes on the caller's stack.
- Single instructions that read or write the sound ports are handed to the interpreter for exact timing.
