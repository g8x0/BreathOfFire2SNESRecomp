# Fixes for bugs in the original game

Every bug here was reproduced in the original game's own code before it was fixed.

## On by default: "Fix crashes in the original game"

Turn it off under Gameplay in the launcher, or with "Fix crashes" on the Fixes page of the in-game settings (Esc). "Smooth battles" is there too: docs/LAG.md.

| Bug | What the original does | Fix |
|---|---|---|
| Trading in a priceless item | At a weapon or armour shop, choose Swch and offer equipment worth 0 (the DragonSD, for example). The screen goes black and the game is dead. The shop does refuse the item, but its refusal ("We can't use it as a trade-in", message `$0905`) has two lines and the box has one. The code that pads the line with blanks (`$C3:AC68`) stops only at exactly the end of that line, which it has already passed, so it writes blank tiles over all of memory. | The shop says "We can't sell it" (message `$0906`), as the Sell menu does. Hook at `$C3:D8C5`. |

Check: `tools/route/lua/check_fixes.lua`.
