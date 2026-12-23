-- Lifetime stats and the speedrun timer (src/bof2_lifetime.c, bof2_timer.c). From late45 or any save with a strong party.
local function opt(v) game.command("option", v) end
local function stat(k) return tonumber(game.command("stat", k)) end
local function timer() return game.command("timer", "") end
opt("Stats=1") opt("RandomBattles=0")
frames(5)
check("time is counted", stat("frames") > 0 and stat("frames") <= 6)

-- Steps: ten tiles he walks himself, and none when a script moves him.
local n0, x0 = stat("steps"), rd8(A_X)
local taken = 0
for i = 1, 40 do
  local x, y = pos()
  if taken < 10 and step(({ "Right", "Left", "Down", "Up" })[i % 4 + 1]) and (rd8(A_X) ~= x or rd8(A_Y) ~= y) then taken = taken + 1 end
  frames(16)
end
check("steps " .. taken, taken >= 5 and stat("steps") - n0 == taken, stat("steps") - n0)

-- A battle won: result, enemies, rewards, biggest hit.
local want, zen = #enemies(0x24), zenny()
battle(0x24) fight()
check("a battle won", stat("battles") == 1 and stat("won") == 1 and stat("fled") == 0 and stat("wiped") == 0)
check("enemies " .. want, stat("enemies") == want, stat("enemies"))
check("zenny as paid", stat("zenny") == zenny() - zen, stat("zenny"))
check("a biggest hit", stat("biggest_hit") > 0)
print("biggest hit " .. stat("biggest_hit") .. ", exp " .. stat("exp"))

-- A save state taken inside a battle: loading it counts nothing twice.
savestate.saveslot(9) emu.frameadvance()
battle(0x24) frames(120)
local b = stat("battles")
savestate.loadslot(9) emu.frameadvance() frames(60)
check("a load ends no battle", stat("battles") == b and stat("won") == 1 and stat("fled") == 0)

-- Fled: right of the attack is Run. A refused try costs a round, so it is tried again.
battle(0x24) frames(150)
for _ = 1, 60 do if not in_battle() then break end press("Right", 3, 8) press("A", 3, 60) end
wait_until(function() return free() end, 900, "field after fleeing")
check("fled", stat("fled") == 1 and stat("won") == 1 and stat("wiped") == 0)

-- Lost: one HP each against enemies that do not fall. A lucky kill can still win it, then it is fought again.
local wins
for _ = 1, 4 do
  wins = stat("won")
  battle(0x24) frames(150)
  for i = 0, 3 do if rd8(0x1000 + 0xA0 * i) >= 0x80 then mainmemory.write_u16_le(0x1048 + 0xA0 * i, 1) end end
  for i = 0, 5 do if rd8(0x1400 + 0x80 * i) >= 0x80 then
    mainmemory.write_u16_le(0x144A + 0x80 * i, 30000) mainmemory.write_u16_le(0x1448 + 0x80 * i, 30000) end end
  for n = 1, 1500 do if not in_battle() then break end press("A", 3, 12) end
  frames(60)
  if stat("wiped") > 0 then break end
  wait_until(function() return free() end, 900, "field after winning") check("a win is not a loss", stat("won") == wins + 1)
end
check("lost", stat("wiped") == 1 and stat("won") == wins and stat("fled") == 1, stat("wiped"))
check("four knock-outs", stat("kos") >= 4 and stat("kos") <= 16, stat("kos"))   -- more when Will gets someone up again
check("a biggest hit taken", stat("biggest_taken") > 0)
savestate.loadslot(9) emu.frameadvance() frames(5)

-- Off: nothing moves any more, and what was counted stays for when it is switched on again.
opt("Stats=0")
local f, all = stat("frames"), stat("all.won")
frames(30)
check("off: nothing is counted", stat("frames") == f)
opt("Stats=1") frames(3)
check("on again: everything played is kept", all > 0 and stat("all.won") == all)
opt("Stats=0")
