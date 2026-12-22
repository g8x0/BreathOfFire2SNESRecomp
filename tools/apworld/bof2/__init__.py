"""Breath of Fire II (SNES, USA) for Archipelago, played with the Breath of Fire II recomp's built-in client.

Locations are the chests, dressers and sunken chests the game can give an item from, and the five points where it hands
over a key item that opens the story (data.py, made by tools/apworld/gen_data.py; no ROM is needed to generate). The
story is a line, and those five items are its gates: each was read in the game's code and tried in the running game
(docs/RANDOMIZER.md, "What was proven"). Everything else the story needs is given by the story itself and stays where it
is. The goal is winning the last battle in Infinity."""
from __future__ import annotations

from collections.abc import Mapping
from typing import Any

from BaseClasses import Item, ItemClassification, Location, Region, Tutorial
from worlds.AutoWorld import WebWorld, World

from . import data
from .options import Bof2Options, KeyItems

GAME = "Breath of Fire II"
BASE = 0x0B2F0000        # src/bof2_ap.c has the same
KEY_ITEM = 0x100
WORLD_VERSION = "0.1.0"

# The story's stretches. Each needs the key item before it, and everything the stretches before it need.
STAGES = ("The Coliseum", "SimaFort", "The Whale", "Evrai", "The Resistance", "Infinity")
GATES = ("D-R-Key", "Royal Ring", "Whale Bell", "Evidence", "Evrai Rx")

ZENNY = range(0x53, 0x57)
# Items that raise a stat for good.
LASTING = frozenset(("Stamina", "PwrFood", "LuckCndy", "WiseBL", "GutsBL", "Cond-Up"))


def kind(item: int) -> str:
    if item >= KEY_ITEM:
        return "Key Items"
    if item in ZENNY:
        return "Zenny"
    return "Items" if item < 0x5C else "Weapons" if item < 0xB3 else "Armor"


def classification_of(item: int) -> ItemClassification:
    if item >= KEY_ITEM:
        return ItemClassification.progression
    if kind(item) in ("Weapons", "Armor") or data.ITEMS[item] in LASTING:
        return ItemClassification.useful
    return ItemClassification.filler


NUMBER_OF = {name: item for item, name in data.ITEMS.items()}


def _groups(pairs: list[tuple[str, str]]) -> dict[str, set[str]]:
    out: dict[str, set[str]] = {}
    for group, name in pairs:
        out.setdefault(group, set()).add(name)
    return out


class Bof2Item(Item):
    game = GAME


class Bof2Location(Location):
    game = GAME


class Bof2Web(WebWorld):
    theme = "stone"
    tutorials = [Tutorial(
        "Setup Guide", "Playing Breath of Fire II in Archipelago with the Breath of Fire II recomp's built-in client.",
        "English", "setup_en.md", "setup/en", ["Breath of Fire II Recomp"])]


class Bof2World(World):
    """Ryu, whose family was forgotten overnight, takes up work as a Ranger and follows a trail of demons to the god of
    the Church of Evrai."""
    game = GAME
    web = Bof2Web()
    options_dataclass = Bof2Options
    options: Bof2Options
    item_name_to_id = {name: BASE + item for item, name in data.ITEMS.items()}
    location_name_to_id = {row[1]: row[0] for row in data.LOCATIONS}
    item_name_groups = _groups([(kind(item), name) for item, name in data.ITEMS.items()])
    location_name_groups = _groups([(row[1].split(" - ")[0], row[1]) for row in data.LOCATIONS])
    required_client_version = (0, 6, 8)
    topology_present = True

    def _shuffled(self) -> bool:
        return self.options.key_items.value == KeyItems.option_shuffled

    def _event(self, region: Region, name: str, item: str) -> None:
        location = Bof2Location(self.player, name, None, region)
        location.place_locked_item(Bof2Item(item, ItemClassification.progression, None, self.player))
        region.locations.append(location)

    def create_regions(self) -> None:
        player = self.player
        menu = Region("Menu", player, self.multiworld)
        stages = [Region(name, player, self.multiworld) for name in STAGES]
        self.multiworld.regions += [menu, *stages]
        menu.connect(stages[0])
        for i, gate in enumerate(GATES):
            stages[i].connect(stages[i + 1], f"{gate} opens {STAGES[i + 1]}", lambda state, gate=gate: state.has(gate, player))

        others = bool(self.options.progression_in_world)
        for id_, name, stage, missable, item in data.LOCATIONS:
            region = stages[stage]
            if item >= KEY_ITEM and not self._shuffled():    # it stays: an event, not a location
                self._event(region, f"{name} (vanilla)", data.ITEMS[item])
                continue
            location = Bof2Location(player, name, id_, region)
            if missable:
                location.item_rule = lambda item: not item.advancement
            elif not others:
                location.item_rule = lambda item: not item.advancement or item.player == player
            region.locations.append(location)
        self._event(stages[-1], "Last battle won", "Victory")

    def create_item(self, name: str) -> Bof2Item:
        return Bof2Item(name, classification_of(NUMBER_OF[name]), self.item_name_to_id[name], self.player)

    def create_items(self) -> None:
        self.multiworld.itempool += [self.create_item(data.ITEMS[item]) for *_, item in data.LOCATIONS
                                     if item < KEY_ITEM or self._shuffled()]

    def set_rules(self) -> None:
        self.multiworld.completion_condition[self.player] = lambda state: state.has("Victory", self.player)

    def get_filler_item_name(self) -> str:
        return "Herb"

    def fill_slot_data(self) -> Mapping[str, Any]:
        return {
            "world_version": WORLD_VERSION,
            "key_items": "shuffled" if self._shuffled() else "vanilla",
            "progression_in_world": bool(self.options.progression_in_world),
            "death_link": bool(self.options.death_link),
        }
