-- Rewind across a battle start: from the battle back to the field, walk, then into the same battle again.
-- Start from a state where Ryu can move, e.g. the 7_save checkpoint. The ring holds about 6 seconds.
local x, y = pos()
battle(0x24)
frames(120)
check("in battle", in_battle())
game.command("rewind", "50")
frames(1)
check("rewound out of the battle", not in_battle())
wait_until(function() return free() or in_battle() end, 900, "control or the battle again")
check("the game goes on", free() or in_battle())
if in_battle() then frames(300) check("the battle runs", in_battle()) else check("same place", select(1, pos()) == x and select(2, pos()) == y) end
