# Breath of Fire II: Archipelago setup

Breath of Fire II is played in Archipelago with the **Breath of Fire II recomp**, a native PC version of the SNES game
that runs from your own Breath of Fire II (USA) cartridge dump. The Archipelago client is built into the game: there is
no emulator, no Lua script, no patch file and nothing else to run.

## What you need

- The Breath of Fire II recomp release. It includes the **Breath of Fire II Companion** (the launcher) and this world, as
  `archipelago\bof2.apworld` in the game folder.
- Your own Breath of Fire II (USA) ROM, set up once in the Companion.
- [Archipelago](https://github.com/ArchipelagoMW/Archipelago/releases) 0.6.8 or newer, only if you generate a game
  yourself. Players joining someone else's room do not need it.

## Joining a room

1. Open the Companion and go to its **Archipelago** page.
2. Turn **Archipelago** on and fill in **Server** and **Port** (from the room page), your **Slot name** (exactly as in
   your player YAML) and the room's **Password** if it has one. The password is stored encrypted for your Windows account.
3. Press **Test connection**. It tells you in plain words whether the room accepts that slot and password.
4. Press **Play**. The game connects by itself, says so at the top of the screen, and reconnects if the link drops. Start
   a new game, or load a save from that room: each room keeps its own saves.

Play in English or with a text-only translation. A translation that changes the game's own program cannot join a room;
the game says so.

## Making your player YAML

On the same page, press **Save player YAML**. It writes `<Slot name>.yaml` into Archipelago's `Players` folder with your
slot name and your choices. You can also write one by hand:

```yaml
name: YourName
game: Breath of Fire II
requires:
  version: 0.6.8
Breath of Fire II:
  key_items: shuffled
  progression_in_world: 'true'
  death_link: 'false'
```

## Generating and hosting

1. In the Companion, press **Install Breath of Fire II into Archipelago**. It copies `bof2.apworld` into Archipelago's
   `custom_worlds` folder. (By hand: copy `archipelago\bof2.apworld` from the game folder there.)
2. Put everyone's YAML files in Archipelago's `Players` folder and run **Generate** from the Archipelago launcher. No ROM
   is needed to generate.
3. Host the result as usual.

## While playing

- A chest or dresser with another player's item names it with a short name and gives you nothing. A window at the top of
  the screen names the item in full and who gets it.
- Your items arrive one at a time while you are free to walk around, not in a menu, message or battle. A full bag holds
  them until you make room.
- **DeathLink** (if on): when your party falls in battle, everyone else with DeathLink falls too. When someone else falls,
  your party falls in battle: at once if you are fighting, otherwise in your next battle. You can switch DeathLink in the
  in-game settings menu.
- The goal is winning the last battle in Infinity.
