# Breath of Fire II

## Where is the options page?

The options are in your player YAML (see the setup guide). The Breath of Fire II Companion's Archipelago page writes one
for you.

## What is randomized?

The items in chests, in dressers and in the sunken chests you fish up. Locations are named by place, for example
"Coursair - Left dresser upstairs at the inn".

With `key_items: shuffled` (the default) the five key items that open the story are in the pool too: D-R-Key, Royal Ring,
Whale Bell, Evidence and Evrai Rx. The moments when the game hands them over become locations. The logic follows the
story, so every seed can be finished. A key item that arrives before its point in the story waits and joins your bag
there. `key_items: vanilla` leaves them in place.

Party members, shops, the TownShip houses and every other story item stay where the game puts them.

## What is the goal?

Win the last battle in Infinity.

## Can other games' progression items be in Breath of Fire II?

Yes, with `progression_in_world` on (the default). The logic knows how far into the story each location is. A place that
closes for good, or that is not proven to stay open, never holds one.

## What does another world's item look like?

The chest or dresser names it with a short name (the game's names have eight letters) and gives nothing. A window at the
top of the screen names the item in full and who gets it. Every item of yours, including the ones you find yourself,
comes from the server and arrives while you walk around.

## DeathLink

With `death_link` on: when your party falls in battle, everyone with DeathLink falls too. When someone else falls, your
party falls in battle: at once if you are fighting, otherwise in your next battle.
