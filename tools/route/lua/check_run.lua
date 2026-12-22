-- Run (src/bof2_run.c): twice the speed only with B, same tiles, followers behind, one count a step. From 7_save.
local function opt(v) game.command("option", v) end
opt("RandomBattles=0") opt("Run=0")
if FOUR then party("Ryu", "Sten", "Spar", "Nina") end
tp(0x23)
local x0, y0 = pos()
walk(function(x, y, t) return math.abs(x - x0) + math.abs(y - y0) >= 8 and t ~= 4 and t ~= 5
  and open_right(x, y) end, "a straight line")
frames(20)
savestate.saveslot(9) emu.frameadvance()
local walkers = { 0x12C0, 0x1000, 0x10A0, 0x1140 }
-- Holds the buttons for some steps back and forth; returns frames a step, the steps counted, where all ended.
local function pace(b, n)
  savestate.loadslot(9) emu.frameadvance()
  mainmemory.write_u8(A_STEPS, 0)
  local f0, taken = emu.framecount(), 0
  for _, d in ipairs{ "Right", "Left" } do
    for _ = 1, n do
      local x = rd8(A_X)
      for _ = 1, 40 do
        joypad.set(btn(d .. b), 1) emu.frameadvance()
        if rd8(A_X) ~= x then taken = taken + 1 break end
      end
      if not free() then fail("something interrupted the walk") end
    end
  end
  local f = emu.framecount() - f0
  frames(40)
  local count = rd8(A_STEPS)
  local at = {}
  for _, w in ipairs(walkers) do at[#at + 1] = string.format("%d,%d", rd16(w + 6), rd16(w + 9)) end
  return f / (2 * n), count, table.concat(at, " "), taken
end
local offc, runc
local off, _, offp = pace("+B", 5)
opt("Run=1")
local walkf, _, walkp = pace("", 5)
local runf, _, runp, taken = pace("+B", 5)
opt("Run=2")
local alf, _, alp = pace("", 5)
local alw = pace("+B", 5)
-- Four steps, never enough for a battle, with the encounter count running.
opt("RandomBattles=3")
_, runc = pace("+B", 2)
opt("Run=0")
_, offc = pace("+B", 2)
print(string.format("frames a step: off+B %.1f, hold-B without B %.1f, with B %.1f, always %.1f, always+B %.1f", off, walkf, runf, alf, alw))
print("steps counted " .. offc .. " / " .. runc .. ", ended at " .. offp .. " | " .. runp)
check("off: B changes nothing", off > 13 and off < 17)
check("hold B: walks without B, runs with it", walkf == off and runf < 9)
check("always: runs, B walks", alf < 9 and alw == off)
check("ten tiles, counted once each", taken == 10 and offc == 4 and runc == 4)
check("everyone ends on the same tiles", offp == runp and offp == alp and offp == walkp)
