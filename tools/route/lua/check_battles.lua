-- Random battles (src/bof2_battles.c): steps to a battle at each setting. Start from 7_save.
local function opt(v) game.command("option", v) end
opt("RandomBattles=3")
tp(0x23)
local x0, y0 = pos()
encounters(false)                                       -- at level 1 he would not survive every walk there
walk(function(x, y, t) return math.abs(x - x0) + math.abs(y - y0) >= 8 and t ~= 4 and t ~= 5 and open_right(x, y) end, "an inner tile")
frames(20)
encounters(true)
savestate.saveslot(9) emu.frameadvance()
local function steps(cap)
  for i = 1, cap do
    step(i % 2 == 0 and "Left" or "Right")
    if in_battle() or rd8(A_REQ) == 4 then return i end
  end
  return cap
end
-- The mean number of steps over some battles, each from the same place after a different wait.
local function mean(v, n)
  opt("RandomBattles=" .. v)
  local sum = 0
  for i = 1, n do savestate.loadslot(9) emu.frameadvance() mainmemory.write_u8(A_STEPS, 0) frames(7 * i) sum = sum + steps(300) end
  return sum / n
end
local N = BATTLES or 12   -- a script with BATTLES = 5 before this one is quicker
local m = {}
for v = 1, 8 do m[v] = mean(v, N) end
print(string.format("steps to a battle: 1/4 %.1f, 1/2 %.1f, normal %.1f, 2x %.1f, 3x %.1f, 4x %.1f, 8x %.1f, 16x %.1f", table.unpack(m)))
check("each setting meets more than the one before", m[1] > m[2] and m[2] > m[3] and m[3] > m[4] and m[4] > m[5] and m[5] >= m[6] and m[6] > m[8] and m[7] >= m[8])
check("a quarter and four times are about that", m[1] > 2.5 * m[3] and m[6] < m[3] / 2.5)
opt("RandomBattles=0")
savestate.loadslot(9) emu.frameadvance()
check("off: none in 300 steps", steps(300) == 300)
frames(16)
battle(0x24) frames(100)                               -- the way scripted battles start does not ask
check("off: a battle that is started still happens", in_battle())
opt("RandomBattles=3")
fight()
