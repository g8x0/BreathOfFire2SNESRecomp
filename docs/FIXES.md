# Fixes for bugs in the original game

Every bug here was found in the original game's own code and shown happening in the running original before it was
fixed. Each fix has a switch under Gameplay in the launcher and on the Fixes page of the in-game settings
(Esc). The keys are in `[Gameplay]` of config.ini. "Smooth battles", on the same page, is in docs/LAG.md. With a switch off, the original code runs unchanged.

Check: `tools/route/lua/check_fixes.lua` plays every bug with the switch off and again with it on.

## On by default: "Fix crashes in the original game" (`FixCrashes`)

| Bug | What the original does | Fix |
|---|---|---|
| Trading in a priceless item | At a weapon or armour shop, choose Swch and offer equipment worth 0 (the DragonSD, for example). The screen goes black and the game is dead. The shop does refuse the item, but its refusal ("We can't use it as a trade-in", message `$0905`) has two lines and the box has one. The code that pads the line with blanks (`$C3:AC68`) stops only at exactly the end of that line, which it has already passed, so it writes blank tiles over all of memory. | The shop says "We can't sell it" (message `$0906`), as the Sell menu does. Hook at `$C3:D8C5`. |

The same padding code is called with other messages from 60 places. The width of every message those calls can name was
worked out from the script data: 256 item and 84 spell descriptions, 32 key items, the shop, bank, shaman and menu
questions, and the battle speeches. The line holds 28 characters. `$0905` is the only one that does not fit. The closest
are the messages with a number in them: "Trout had taken N coins!" is exactly 28 with five digits, and he can take at most
65535.

## Off by default: they change battles or stats

| Switch | What the original does | Evidence | Fix |
|---|---|---|---|
| The Ag-Up spell works (`FixAgilityUp`) | The spell Ag-Up sets a condition that does nothing. `$C2:497E` doubles agility and caps it at 511, then `$C2:4989` loads the old value (`LDA $66`) where it should store the new one. The other conditions beside it do store. | Ryu, agility 113, casts Ag-Up on himself: the condition is set and he still has 113. Fixed: 226. Def-Up beside it works (282 to 338). | The hook at `$C2:4989` stores the value, so the load reads it back. |
| Shamans change luck (`FixShamanLuck`) | The shaman table (ROM `0x58B10`) has luck bonuses, uniting works them out and keeps them (`$7E:5548`), but the step that adds them to the stat, `$C3:B4D1`, is a bare RTS with the complete adding code unused behind it. | A bonus of 40 with base luck 112: luck stays 112. Fixed: 153 with base 113. | The hook at `$C3:B4D1` adds it, 255 at most. It shows when the game next works out that character's stats. |
| Kuwadora's last phase (`FixKuwadora`) | Below a quarter of his HP bit 7 of his phase (`$1460`) is set, and a third table of actions with spells in it should be used. `$C2:66CC` tests the wrong number (X, just increased), so that table is never reached. | Phase `$80`, 16 rounds: always a plain attack. Fixed: 9 spells in 16 rounds. | The hook at `$C2:66CF` picks the third table. |
| Babaruku's spells (`FixBabaruku`) | (1) He has four sets of spells for full, 3/4, 1/2 and 1/4 of his 2500 HP, but `$C2:67F6` reads the HP of the party's first member (`$1048`) and not his own (`$1448`). No one has more than 999, so he is always in the last two sets. (2) `$C2:67CE` compares only the low bytes of his AP, so he drains AP when he has all of it and not when he has little. (3) His spell Shield raises an enemy's magic level by one, 7 at most. His is 7 already, and there `$C2:493D` loads the byte at address 7 of his block, always 0, instead of the number 7 (`LDA $07` for `LDA #$07`). His resistance to status spells is then the lowest instead of the highest. | At 2400 HP and full AP: 9 drains in 12 rounds, and spells of the last set. Fixed: no drain and the first set. With 20 AP left he then does drain. Under Shield his magic level reads 0; fixed: 7. | Hooks at `$C2:67F9`, `$C2:67D9` and `$C2:493F`. |
| Enemies mind their HP and AP (`FixEnemyMagic`) | Three checks that can never be true. Guardian: `$C2:652B` compares the number `$1448` instead of the HP stored there, so he never cures himself. `$C2:6366` (Humus, Magicmas, Road Slug: drain when an eighth of the AP is left) and `$C2:6386` (Witch, Nimufu, Ifeleet, M-Mummy, DinaFung, D-Spirit, Anubus, Kiyhood, Shupri: stop casting then) read the AP one byte off. And one that breaks: when the first Guardeye is dead, a left-over carry at `$C2:65F7` makes the old man look one byte beside the others, so he stops restoring their AP. | Guardian at 100 HP, 12 rounds: no cure; fixed: a cure every round. Witch with 10 of 128 AP: casts in 7 of 14 rounds; fixed: none. Old man, first Guardeye dead, second at 20 AP: no help in 9 rounds; fixed: every round. | Hooks at `$C2:652E`, `$C2:6369`, `$C2:6389`, `$C2:65F7`. |

## Claims about the original, checked

Notes for a hack of this game list five repairs. Four name real bugs, all in the table above: Agility Up, the Holy
Shaman's luck, Kuwadora, and "Habaruku" (Babaruku). The fifth did not hold:

- **"Shupukay counter bug".** Nothing wrong was found in the original. His actions follow the round number (`$C2:66F8`),
  with a second pattern from half HP (`$C2:5726`), and both ran as written for 24 rounds, including the turn on which he
  clears weakening conditions from himself. If the claim means something else, it is not known what.

## Seen, not fixed

- **GutsBT** says "Increase in Guts", but nothing in the game reads it: it is not in the table of accessories that change
  stats (`$C3:BAF9`) and no other code asks for it. The data does not say how much guts it should give, so any number
  would be invented.
- **FastShoe** ("easy to lead off an attack") does have an effect: it raises agility, and who leads off is decided by the
  party's agility (`$C2:44AA`).
- Landing a fish, or a chest while fishing, with a full bag would stop the game for good (`$C3:5441`, `$C3:571B`). It
  cannot happen: the bag is checked before the cast (`$C3:5036`).
- The save's checksum covers the same bytes when written and when read (`$C0:3922`, `$C0:38A4`). No way to lose a save was
  found there.
