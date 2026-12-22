# Mouse in the game's menus

Off at first start. Switch it on in the launcher (page Input, **Mouse in the game's menus**) or in the Esc menu (GAME,
MOUSE, **MOUSE IN MENUS**). It works in the field menus, shops, battle commands and targets, spell and item lists, name
entry, the file menu and every yes-or-no question.

| Mouse | What it does |
|---|---|
| Point at something | The game's own cursor goes there |
| Left click | Goes there and confirms. In dialogue: next page |
| Right click | Back |
| Wheel | Up and down; left and right where a menu is one line |
| Wheel over the prices in a shop | How many to buy |
| Wheel at "Choose Qty." | How many to sell |

In battle you can point at an enemy or a friend as well as at the name. A click on a menu that is still open behind the
one you are in goes back to it. A click on nothing does nothing, except in dialogue. Any key or button on the
controller comes first and stops what the mouse was doing. Walking stays with the d-pad.

**Show the mouse pointer:** automatic (while you move the mouse, and for three seconds after), always, or never.

| Key in `config.ini` `[Gameplay]` | Values | Original |
|---|---|---|
| `Mouse` | 0, 1 | 0 |
| `MousePointer` | 0 automatic, 1 always, 2 never | 0 |

## How it works (`src/bof2_mouse.c`)

The mouse never writes the game's cursor. It presses the d-pad for you (2 frames down, 2 up) and looks after each press
where the cursor went, so the game plays its own sound and rewind records it as a press. A long way takes
a moment: about 15 steps a second.

One rule serves all screens because the game draws them all one way: text is background 3, kept at `$7E:2000` (32 x 28
cells), and what the cursor is on has palette 1, or 4 when greyed out. Several things can be lit (menu, submenu, item);
the newest is the cursor. The word under the pointer in the same frame is the goal. A press that brings the cursor
no nearer is taken back and not tried again there.

Translations with their own program code draw some screens in another way, so the mouse stays off in those
(docs/LANGUAGES.md).

Checks: `tools/route/lua/check_mouse.lua` (field menus and a battle), `check_mouse_new.lua` (a new game set up with
nothing but the mouse), `check_mouse_shop.lua`, `check_mouse_window.lua` (window sizes, pixel shapes, 32:9).

On the GBA battle screen the commands, lists and names are in other places. `Bof2GbaUiPoint` (`src/bof2_gbaui.c`) turns a
place on it into the cell of the SNES game's own box; `check_mouse_gba.lua` checks it.
