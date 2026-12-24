# Gameplay and comfort options

Each option has a row in the launcher (pages Gameplay and Comfort) and in the Esc menu (GAME, pages GAMEPLAY and
COMFORT). They are saved in `config.ini` under `[Gameplay]`, apply at once, and are off at first start, except "Fix
crashes" (docs/FIXES.md). "Smooth battles" is in docs/LAG.md. With every option off the game runs as the original. Addresses are those of the USA ROM.

The switches of the Definitive page (keys `De...`), shared experience, changing the party and damage over 999 are in
docs/DEFINITIVE.md.
The language (`[Language]` `Language`, first row under GAME) is in docs/LANGUAGES.md, with which options work in which.

The table of options is `src/bof2_options.c`. Each game hook is declared in `recomp/bankXX.cfg` with the bytes it
expects, and is armed only while its option is on. At start the log says `[options] menu rows N of N`; a full
settings menu gives an `ERROR` line instead of losing rows silently.

| Key | Values | Original |
|---|---|---|
| `TextSpeed` | 0 original, 1 fast, 2 instant | 0 |
| `Run` | 0 off, 1 hold B, 2 always (B walks) | 0 |
| `RandomBattles` | 0 off, 1 1/4, 2 1/2, 3 normal, 4 2x, 5 3x, 6 4x, 7 8x, 8 16x | 3 |
| `ScarfCollar` | 0 off, 1 on | 0 |
| `BattleSpeed` | 0 normal, 1 2x, 2 3x, 3 4x | 0 |
| `ExpRate`, `ZennyRate` | 0 to 7 for 1x to 8x, 8 for 16x | 0 |
| `MaxStats` | 0 off, 1 on | 0 |
| `ConfirmButton` | 0 right button (Nintendo), 1 bottom button (Xbox) | 0 |
| `ReduceFlashing` | 0, 1 | 0 |
| `WaveEffects` | 0 hold still, 1 on | 1 |
| `FieldGuide`, `GuideKey`, `GuideMonsters`, `GuideSpoilers`, `MissableNotices`, `GuideWindow` | docs/FIELD_GUIDE.md | 0 |
| `Stats`, `Timer`, `TimerStart`, `TimerSplits`, `TimerCorner` | docs/STATS.md | 0 |
| `Mouse`, `MousePointer` | docs/MOUSE.md | 0 |
| `SmoothMotion` | docs/SMOOTH_MOTION.md | 0 |
| `PalettePack` | docs/PALETTE_PACKS.md | off |
| `EnemyHp` | 0 off, 1 bars, 2 bars and numbers | 0 |
| `ShopCompare`, `ShopOwned`, `ClearNotes`, `SortBag` | 0, 1 | 0 |
| `Portraits` | 0 SNES, 1 GBA (docs/GBA.md) | 0 |
| `BattleUi` | battle screen: 0 SNES, 1 GBA (docs/GBA.md) | 0 |
| `GbaColors` | 0 as on the GBA, 1 corrected | 1 |
| `GbaRom`, `PortraitPatch` | full path of the player's own file, or empty | empty |

The options of the page BATTLES AND MENUS are explained in docs/BATTLES_AND_MENUS.md.

## Text speed (`bof2_text.c`)

Dialogue, shop talk and battle results share one text engine (`$C0:7517`, state in `$1C80`). The hook at `$C0:7525`
sends it round again to `$C0:751C` while it is only writing letters: 3 letters a frame for fast, up to 24 for instant,
which fills a page in about three frames. It stops at every state other code waits for: page end, choice, scrolling,
message finished. Pauses written into the text, pages that turn themselves in time with a scene, and lines the player
may not hurry keep their original timing.

## Run (`bof2_run.c`)

Hook at `$C3:138B`, where a normal step gets its speed. A step takes about 7 frames instead of 14 (the game's own double speed) and still covers one
tile, so doors, events, followers and the encounter counter see the same steps. Only normal steps the player makes
with the d-pad are changed. Slow ground, slides, swimming, abilities and scripted walks are not.

What the buttons do while walking (`$C3:24DE`): A talks and acts, X opens the menu, Y uses the leader's ability, L and
R change the leader, Select shows the map on the world map. B and Start do nothing, so B was free for running.

| Leader | Y |
|---|---|
| Ryu, Bow, Spar, Bleu | nothing that moves the party |
| Rand | rolls on the world map, already faster than walking; pushes some objects |
| Katt | hits some objects |
| Nina | flies, from the world map, once the story allows it |
| Sten | reaches across gaps |
| Jean | becomes a frog on the world map and can swim |

## Random battles (`bof2_battles.c`)

The game asks at `$C3:2701`, once at the end of each step, whether a battle starts. The chance grows with the steps
since the last one: none for four steps, certain at 64. Off answers no at once. At 1/2 and 1/4 only that share of the
steps is counted (`$C3:274A`). At 2x to 16x the count and the roll run again after a no (`$C3:279E`). Battles started by
the story never come here, so they still happen when random battles are off.

Average steps to a battle in the test cave: 65 at 1/4, 30 at 1/2, 14.5 normal, 7.8 at 2x, 5.7 at 3x, 4.7 at 4x.

### Better Holy Scarf and Collar

The original looks at the two extras of the member in front (`$105E`, `$1060`) when it rolls (`$C3:2774`): the HolySF (`$45`) halves the
chance, the Collar (`$44`) doubles it, and Smoke (`$12F2`) halves it when neither is worn. A battle is certain at 64 steps all the
same, so the effect is small. The switch looks at all four (`$A0` apart) and makes each step worth half or double instead, as the
rates above do. One of each cancel out, two of a kind count once, and it works together with every rate and with Smoke.

Average steps to a battle in one cave (`tools/route/lua/check_charms.lua`):

| | Nothing | HolySF in front | HolySF on another | Collar in front | Collar on another |
|---|---:|---:|---:|---:|---:|
| Original | 13.1 | 16.9 | 13.1 | 9.7 | |
| Switch on | 13.2 | 23.4 | 23.4 | 7.2 | 7.2 |

It does not work in the Definitive Edition, whose code there is its own.

## Battle speed (`bof2_battlespeed.c`)

The port runs the original battle at 2, 3 or 4 times the pace; nothing in the battle itself is changed, so the same buttons give
the same fight. Only a round is fast (`$0F00` = 6 while `$0C80` = 8). Choosing commands and the results are not, and neither is a
round while the action's name is up (`$0EC0`) or a message is (`$1C80`, and half a second after it). The music plays on at its
own pace. A screen recording or a network game is never sped up. It works in every supported translation.
`tools/route/check_battlespeed.py` plays the same battle at 1x and 4x and compares them.

## Experience and zenny (`bof2_rewards.c`)

Hook at `$C2:0DFF`, before the reward is shown and shared. It multiplies the totals (EXP `$0F34`, zenny `$0F32`), so
the message, the shares and the level-ups all come from the game's own code. A battle gives at most 160000 EXP to
each member (before the game's bonus for low levels), because the results screen has six digits, and 65535 zenny.

## Reduce flashing (`bof2_flash.c`)

Measures every picture and draws it darker when a large part of it brightens suddenly. Works on the picture only, so
every cause is covered. Measured with `tools/route/flash_meter.py`, off and on:

| Run | Flashes a second | Largest flashing area |
|---|---|---|
| Battle spells and dragon spells (`check_magic`) | 15, then 2.5 | 67%, then 14% |
| Test route (story and first battles) | 5, then 1 | 71%, then 4% |

It lowers the risk. It does not make the game certified safe for photosensitive players.

## Wave effects (`bof2_wave.c`)

The game bends pictures by changing a layer's scroll on every line (HDMA; the scroll of a whole layer is kept in
`$C9` to `$D4`). Off finds the parts of a layer that swing back and forth and draws them straight. Splits, slides and
windows are left alone. Seen in the heat haze of map `2A` and in some spells.

## Sound and reading

Music packs and fast-forward sound: [MUSIC.md](MUSIC.md). Jukebox: [JUKEBOX.md](JUKEBOX.md). Text read aloud and
captions: [READ_ALOUD.md](READ_ALOUD.md). Their keys are in `[Sound]`.

## Randomizer and Archipelago

Two pages of their own, in the launcher and under GAME in the Esc menu, kept in `randomizer.ini` and `archipelago.ini`:
[RANDOMIZER.md](RANDOMIZER.md), [ARCHIPELAGO.md](ARCHIPELAGO.md). Both take effect at the next start.

## Checks

`tools/route/README.md` lists the check scripts.
