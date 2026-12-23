# The Definitive page

Rules and numbers of [*Breath of Fire II Definitive Edition*](https://www.romhacking.net/hacks/9157/) 2.3 by ThegreatBen, a fan hack built on Ryusui's retranslation 1.2b, as
switches on the original game. The story text stays the original's. Each switch has a row on the launcher's Definitive
page and on the Esc menu's DEFINITIVE page, is saved in `config.ini` under `[Gameplay]`, works at once and is off at
first start. "All of this page" (Esc) and the two quick setups "Definitive: all on / all off" (launcher) turn everything
at once. With all of them off the game runs as the original, with no native code left out.

The numbers were read by comparing the hack with the retranslation; the rules were written new in C after reading what
the hack does. None of the hack's code, text, music or pictures is here.

| Key | Row | What it does |
|---|---|---|
| `SharedExp` | Shared experience | 1 half, 2 full, 3 equal: members who stay out of the fight learn too |
| `PartyChange` | Change party | 1 button, 2 button and Start: the party screen while walking (E, L3; docs/CONTROLS.md). Needs five members and a home in Township; when it stays shut, a message says why |
| `UncapDamage` | Uncapped damage | up to 9999 a hit, four digits |
| `UncapStats` | Uncapped stats | attack, defence, agility and AP of members up to 999 |
| `DeEnemies` | Enemies | HP, attack, defence, agility, wisdom class and weaknesses |
| `DeItems` | Items and gear | strengths, prices, wearers, effects, elements, two-hit weapons; three new items |
| `DeSpells` | Spells | strength, element, AP; dragons cost a fixed amount |
| `DeLearn` | Spell learning | who learns what, and when; Nina gets Warp and Jean Exit |
| `DeStart` | Starting members | stats and gear of members who join from now on |
| `DeLevels` | Experience and level gains | both curves, and the experience and zenny enemies leave |
| `DeDrops` | Item drops | what, and how often |
| `DeShops` | Shop goods | one helmet in one shop |
| `DeWisdom` | Spells hurt enemies more | an enemy's wisdom no longer lowers spell damage: always 124% |
| `DeStatus` | Status spells hit more | sleep, silence and the like; holy light never misses the undead |
| `DeElements` | Element guards add up | 50%, 25%, 0% with one, two, three pieces (original 81%, 69%, 56%) |
| `DeGear` | Stronger gear effects | see below |
| `DeSkills` | Better skills | Wake, Nature and Will |
| `DeFusion` | Fusion lasts | shamans part only at a knockout, not at a quarter of the HP |
| `DeSmoke` | Smoke stops battles | none for 128 steps (original: fewer, for 64) |
| `DeWarp` | Warp to Dologany | once it has been visited; you land inside, as in the hack |
| `DeBoombada` | Easier Boombada | twenty lessons |
| `DeNames` | Definitive names | items, gear with a sign for its kind, monsters |
| `DeEnding` | Play on after the ending | a button at the last picture; Infinity's strength for Ryu |

## Numbers (`bof2_balance.c`, `bof2_balance_data.c`)

`tools/definitive/gen_balance.py ROM RETRANSLATED DEFINITIVE OUT.c` makes the data: 1317 runs of bytes, each with the
original's bytes beside it, and 16 numbers that sit in code. A switch writes its runs into the loaded cartridge image
(`bof2_romedit.c`; the player's file is not touched), and only if every one of them finds the original's bytes. A
translation that moved a table keeps its own numbers, and the log says so; none of the supported ones did. Numbers in code use `mod_operand`.

`DeLevels` changes the experience each level needs, so every member's experience is moved to the same place on the other
curve when the switch or a save changes sides (`bof2_stats.c`). The side a save is on is kept in `$7E:51DA`, a byte the
game never uses. Stats are worked out again at the start of a frame, outside battle, after each change and each load.

## Rules (`bof2_definitive.c`)

| Rule | Where |
|---|---|
| Spell damage by wisdom | `$C2:4C77` |
| Chance of status spells, instant death | tables `$C1:8E5E`, `$C1:8E76`; `$C2:4754`, `$C2:47A5`, `$C2:58B1` |
| AP costs | `$C2:0AAC`, `$C2:3762`, `$C2:392B`, `$C3:99FA`, `$C3:B796` |
| HP by walking | `$C3:38CD` |
| Shamans parting | `$C2:114C`, `$C3:6D22`, `$C4:D1C8` |
| Smoke | `$C3:2774`; steps left in `$12F2` |
| Warp list and arrivals | `$C3:A5CA`, `$C4:3095` |
| Boombada's teacher | `$C3:C05B`; lessons in `$7E:502F` |
| The end | chapter `$0C8C` 10, scene 6, step $18 |

Gear: DreamBR halves AP costs in battle and in the field. DmndBR and KingHT stop instant death. LifeBR halves elemental
spells and, like SacredSH and SilverHT, the chance of status spells. LoveBR, LifeBR and LifeAR each give back 1 HP a
step, and Spar regains 1 by nature.

The end: the last picture of the credits stands still for ever in the original. A button there now puts the party on the
world map, at HomeTown, in chapter 9 with nothing pending, and Ryu gets Infinity's numbers in the place a shaman's would go: 300
attack, 250 defence, 150 agility, 100 wisdom.

## Names (`bof2_names_data.c`)

The hack has names of up to 16 letters in windows of its own. The original keeps every name in eight bytes and eight
columns: bag, shops, equipment, battle and messages all read the same field. `tools/definitive/names.txt` holds the
names shortened by hand to eight letters. Items that are counted have six, because the count stands in the last two
columns; gear that the bag counts loses its last two there, as the original's own long names do. Most monster names are Ryusui's. People of the story keep their names.

Gear has a sign for its kind first (sword, dagger, bow, claws, staff, ring, whip, armor, clothes, helmet, shield, gloves) and then up to
seven letters. The signs were drawn for this port (`bof2_icons.c`). They use letter codes and font tiles the original leaves
empty, in the tall letters of the menus and the small ones of a battle, so every window draws them by itself. Read aloud,
the randomizer and Archipelago say the kind in words: "Riot staff". A translation with its own letters keeps its own names.

## The whole hack

The hack's script, its music changes, Patty's return, earlier Wind, Devil and Earth shamans, all tenants at once and keeping the Great
Bird live inside its own rewritten program and text, so they are not switches here. To have them, play the hack itself: it is the
language **English (Definitive Edition)**, added from your own download ([docs/LANGUAGES.md](LANGUAGES.md#the-definitive-edition-step-by-step)). There this page is dimmed,
because the hack brings all of it.

## Checks

`tools/route/lua`: `check_share`, `check_party`, `check_uncap`, `check_balance`, `check_rules`, `check_spells`,
`check_field`, `check_ending`, `check_icons`.
