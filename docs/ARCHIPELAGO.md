# Archipelago

Breath of Fire II can join an [Archipelago](https://archipelago.gg) multiworld room. The client is built into the game
(`src/bof2_ap.c`, `src/bof2_ap_net.c`): no emulator, script or patch. The world that Archipelago generates with is
`tools/apworld/bof2`, shipped as `archipelago\bof2.apworld`. The player's guide is
[tools/apworld/bof2/docs/setup_en.md](../tools/apworld/bof2/docs/setup_en.md).

## The launcher's Archipelago page

- **What to do next** checks each step (slot name, Archipelago installed, the world installed and up to date, player YAML
  saved, server and port, Archipelago on) and names the first one still to do.
- **Install Breath of Fire II into Archipelago** copies the world into Archipelago's `custom_worlds`.
- **Test connection** tries server, port, slot name and password without starting the game.
- **Save player YAML** writes your YAML into Archipelago's `Players` folder.

Rows: Archipelago on/off, Server, Port, Slot name, Password, DeathLink, and two that only go into the YAML: **Key items** and
**Other games' progression items in Breath of Fire II**. On Windows the password is stored encrypted for your account
(`PasswordProtected`), never shown again and never written to a log.

In the Esc menu: GAME, **ARCHIPELAGO**: status, items taken, on/off, DeathLink.

## Joining a room

1. Fill in the page, press **Test connection**, then play. The game connects by itself, says so at the top of the screen,
   and reconnects if the link drops.
2. Start a new game or load a save from that room. Each room and slot has its own saves in `saves/ap/<room>-<slot>`.

While Archipelago is on, the randomizer and RetroAchievements are off. In a translation that changes the game's own program
Archipelago is off and says why.

## What is in the pool

180 locations: 127 chests, 8 sunken chests, 40 dressers and the 5 moments when the story hands over a key item that opens it
(D-R-Key, Royal Ring, Whale Bell, Evidence, Evrai Rx). The items are those places' own. Options:

| Option | Values |
|---|---|
| `key_items` | `shuffled` (default): the five key items are in the pool. `vanilla`: they stay |
| `progression_in_world` | on (default): other games' needed items may lie here. Off keeps them out |
| `death_link` | DeathLink |

- **The logic** follows the story: six stretches, each opened by the next key item ([RANDOMIZER.md](RANDOMIZER.md), "What was
  proven"). Places that can be missed never hold a needed item.
- **A key item that comes early waits.** A message says until when, and it joins your bag at that point in the story.
- **Finding a place** shows the item's name in the game's own window (eight letters for other games' items) and gives nothing.
  A window at the top of the screen says in full what was sent to whom.
- **Every item comes from the server**, yours too, one at a time while you can walk. A full bag waits until you make room.
- **Loading an older save** brings back what came after it, once: the count is kept in the save itself.
- **Playing without the server** works. What you found is told when it is back.
- **Hints** about your items and places are shown.
- **The goal** is winning the last battle in Infinity.
- **DeathLink:** a lost battle is sent once. One from somebody else makes your party fall in battle, at once or in the next one.
  Outside battle nothing happens, so a save is never touched. That defeat is not sent back.

Not in the pool: shops, TownShip houses, party members, other story items.

## Checks

No check connects to anything but 127.0.0.1.

| Check | What it shows |
|---|---|
| `python tools/apworld/check_world.py --seeds 3000` | the world's own tests, then rooms of 2 to 4 players with a made-up other game, filled as Archipelago does it and played through by a separate solver. It uses small stand-ins for Archipelago's classes |
| `python tools/apworld/gen_data.py <ROM> --check` | `data.py` matches the ROM and `src/bof2_locations.inc` |
| `python tools/test/ap/ap_test.py --exe .. --rom .. --state .. --data ..` | the game against a room on this PC (`tools/test/ap/room.py`, which speaks Archipelago's protocol): items, saves, wrong password, DeathLink, key items, two players |
| `python tools/test/ap/real_room.py --exe .. --rom .. --state .. --data .. --server .. --room ..` | two copies of the game and a ChecksFinder player in a room made by the real Archipelago generator and hosted by its server on this PC. Last run with Archipelago 0.6.8 |
| `python tools/test/ws/ws_test.py <bof2_ws_test.exe>` | the WebSocket part alone, with compression |

**Not done yet:** a room generated and hosted by Archipelago itself. Its source was not on the PC this was built on. With it:
`python -m pytest worlds/bof2/test` from an Archipelago 0.6.8 checkout with this world linked in as `worlds/bof2`, then
`MultiServer.py <room>.zip --host 127.0.0.1` and two copies of the game.
