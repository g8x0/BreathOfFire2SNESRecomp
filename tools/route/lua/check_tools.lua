-- Checks the test tools (testtools.lua). Start it from the 7_save checkpoint.
encounters(false)                                       -- at 3x he would not survive the walk alone
tp(0x23)
check("teleport", map() == 0x23 and free())
local x0, y0 = pos()
walk(function(x, y, t) return math.abs(x - x0) + math.abs(y - y0) >= 8 and t ~= 4 and t ~= 5 end, "an inner tile")
local function pace(n)                                  -- steps until a battle starts
  for i = 1, n do
    step(i % 2 == 0 and "Left" or "Right")
    if in_battle() or rd8(A_REQ) == 4 then return i end
  end
end
encounters(false)
check("encounters off for 150 steps", pace(150) == nil)
party("Ryu", "Sten", "Spar", "Nina")
for _, w in ipairs{ "Ryu", "Sten", "Spar", "Nina" } do set_level(w, 45) end
check("party of four", rd8(0x1000) > 0 and rd8(0x10A0) > 0 and rd8(0x1140) > 0 and rd8(0x11E0) > 0
  and rd8(0x5051) == IDS.Sten and rd8(record(IDS.Nina) + 7) == 45)
check("level 45 HP from the ROM's table", rd16(record(IDS.Ryu) + 0x0A) == 340)
give(0x01, 12)
check("items", rd8(0x5062) == 1 and rd8(0x5063) == 9 and rd8(0x5064) == 1 and rd8(0x5065) == 3)
frames(30) press("X", 3, 90)
check("menu opens with them", mode() == 6)
for _ = 1, 10 do if free() then break end press("B", 3, 40) end
encounters(true)
frames(16)
local n = pace(400)
check("encounters on", n ~= nil, "none in 400 steps")
fight() talk_out()
tp(0x02)
battle(0x41)                                           -- in a town, where the game has none
frames(150)
local seen = 0
for i = 0, 4 do if rd8(0x1400 + 0x80 * i) >= 0x80 then seen = seen + 1 end end
check("forced battle in a town", in_battle() and seen >= 1 and seen <= #enemies(0x41), seen .. " enemies")
fight()
