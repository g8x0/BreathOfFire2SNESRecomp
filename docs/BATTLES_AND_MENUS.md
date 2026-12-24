# Battles and menus

Extras drawn by the port on top of the game's own picture. All are off at first start. Rows: launcher page "Battles
and menus", Esc menu page BATTLES AND MENUS, `[Gameplay]` in `config.ini`.

They are drawn into the finished picture at the game's own resolution (`src/bof2_panel.c`), with the letters, window
pieces and colours the game has loaded at that moment. Shaders, fades, screenshots and widescreen treat them as part
of the picture. Nothing in the game's memory is changed.

## Enemy HP (`src/bof2_enemyhp.c`)

A small copy of the party's gauge under each enemy, green, yellow or red, and the HP left. It follows the point the
enemy stands on. It is not drawn while the enemy is hidden, under a window, or while a spell fills the screen. Enemies
with 65535 HP cannot be beaten; they show an empty gauge and `???`.

The original hides the HP of some enemies on purpose (a `?` in the target window). This option shows it for them too.

## Compare gear in shops (`src/bof2_menuinfo.c`)

The buy list of the original only darkens the portraits of members who cannot wear the thing. With the option on, each
portrait has the change of attack (weapons) or defense (the rest) on its lower edge, and `V` with the change of vigor on
its upper edge when the weight changes it. `E` means that member wears it now. From 16:9 up, a window beside the
picture lists every member who has joined, with all changes at 21:9 and the new totals at 32:9.

The numbers come from a copy of the game's own stat routine (`$C3:B3BA`), including bonuses of single items and of
united shamans, so a united member is compared in the united form. The equip page and the shop's Swch page of the
original compare already. The equip page shows nothing for a thing that changes no number (fishing rods, charms), so there
the option writes "same" beside each stat.

Shops come in two kinds of list (`$1CBB` 4 and 7). Both can sell gear beside the portraits. Item shops show the bag's free
places instead of portraits; for the accessories they sell, the window beside the picture has the changes (16:9 and up).
Next-level experience is on the original's menu page too.

## Show what you own in shops

Bag and storage together, and how many are worn. An item shop already shows how many
are in the bag; there the port adds how many are stored, or "Own" when the bag has none.

## Clearer descriptions (`src/bof2_notes.c`)

| | Original | On |
|---|---|---|
| Spark | Flame stone Single | Fire power 25, one foe |
| Bolt X | Thunder iron hammer All | Thunder power 180, all foes |
| Ryu's dragons | Use this during the fight. | Breath of fire, all foes |
| HeroBT | Increase Off. | Off. up 10 |
| WiseHoop | Increase in wisdom | Wisdom up 10 |
| DmndBR, SkullBR | It has strange powers? | Halves sudden death; Sudden death more likely |
| Collar | It has strange powers? | You meet more enemies |
| LifeBR | It looks very effective | No sudden death, no zombie |

Fourteen attack spells, seven dragons and 26 pieces of equipment change. Power, element and target are read from the
spell's data and its effect routine, bonuses from the table the stat routine uses. A spell's damage is its power plus
up to 7, then the enemy's resistance. Equipment whose effect was not found in the code keeps its line. A ROM with
other texts (a translation) keeps its own.

A line may have 28 letters. The game does not check: letter 29 overwrites the border of the box, and in battle the
picture then stays black.

The change is an edit of the loaded cartridge image; the ROM file is not touched.

## Keep the bag in order (`src/bof2_bag.c`)

Runs the item menu's "Clean" by itself whenever the menu, a shop or a battle opens: by item number, stacks joined up
to nine. The bag has 48 places from the start of the game, so there is nothing to enlarge.

Check: `tools/route/lua/check_menuinfo.lua`.
