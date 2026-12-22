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
