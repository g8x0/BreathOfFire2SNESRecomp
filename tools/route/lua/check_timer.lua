-- Speedrun timer (src/bof2_timer.c) and what the stats keep with a save file. From 6_menu: saves at the statue, then
-- wins the story battle that is the first split.
local function opt(v) game.command("option", v) end
local function stat(k) return tonumber(game.command("stat", k)) end
local function timer() local a, b, c, d = game.command("timer", ""):match("(%d+) (%d+) (%d+) (%d+)") return tonumber(a), tonumber(b), tonumber(c), tonumber(d) end
opt("Stats=1") opt("Timer=2") opt("TimerStart=1") opt("RandomBattles=0")
check("waits", timer() == 1)
leave() walk_to(59, 52) face(1) press("A", 3, 40)
talk_out(6000, 60)
local steps = stat("steps")
check("steps before the save", steps > 0)

-- Reset, and choose that file: the timer starts, and the stats of the file are back.
client.reboot_core()
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
for _ = 1, 60 do if map() ~= 0x26C then break end press(_ % 2 == 1 and "Start" or "A", 4, 60) end
wait_until(free, 900, "play")
local state, f0 = timer()
check("a file chosen starts the run", state == 2)
check("its stats are back", stat("steps") == steps, stat("steps"))
frames(100)
local _, f1 = timer()
check("one count a frame", f1 - f0 == 100, f1 - f0)

-- A story battle won is a split.
frames(16) mainmemory.write_u8(0x0CA7, 0x04) mainmemory.write_u16_le(0x0CA8, 0x2FE) mainmemory.write_u8(A_REQ, 4)
wait_until(in_battle, 600, "the battle")
frames(150)
for i = 0, 5 do if rd8(0x1400 + 0x80 * i) >= 0x80 then mainmemory.write_u16_le(0x1448 + 0x80 * i, 1) end end
for _ = 1, 300 do if not in_battle() then break end press("A", 3, 12) end
frames(5)
local s2, _, splits, practice = timer()
check("a boss is a split", s2 == 2 and splits == 1 and practice == 0, game.command("timer", ""))
check("counted as a story battle won", stat("battles_story") == 1 and stat("won") == 1 and stat("enemies") == 1)
if OUT then game.command("hud", OUT .. "tm.bmp") end

-- A save state makes the run practice; off stops it.
savestate.saveslot(9) emu.frameadvance() savestate.loadslot(9) emu.frameadvance() frames(3)
local _, _, _, p2 = timer()
check("a save state makes it practice", p2 == 1)
opt("Timer=0") opt("Stats=0") frames(3)
check("off", timer() == 0)
