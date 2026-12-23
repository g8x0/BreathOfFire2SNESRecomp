-- Chapter 6: the Wise Tree's dream, SkyTower's fog, the field of Rand's mother. Rough, as 05: every step worked once by hand,
-- the file as a whole has not been run. Honest: herbs and dragon magic for Aruhamel, who makes the others forget their spells.
local TUNLAN, FARM = { 50, 61 }, { 41, 43 }
local function scene(done, cap)
  local quiet = 0
  for _ = 1, cap or 900 do
    if done and done() then return true end
    if free() and not in_battle() then quiet = quiet + 1 emu.frameadvance() else talk_out() quiet = 0 end
    if not done and quiet > 300 then return true end
  end
  return done and done() or false
end
local function talk_to_all() for i = #people(), 1, -1 do if in_battle() then return end if people()[i] then try_talk(people()[i]) end end end
local DIRS = { { "Up", 0, -1 }, { "Right", 1, 0 }, { "Down", 0, 1 }, { "Left", -1, 0 } }
local function hit(x, y)                               -- a stone, bush or stump of the field
  for d = 1, 4 do
    local a, b = x - DIRS[d][2], y - DIRS[d][3]
    if walk(function(p, q) return p == a and q == b end, "next to it") == "there" then face(d) press("A", 3, 40) if in_battle() then fight() end talk_out() heal_up(0.6) return end
  end
end
goals{
  { "into the Wise Tree's mind", function() return S(0xAB) end, function()
    goto_map(0x14)
    change_party(TUNLAN[1], TUNLAN[2], { "Ryu", "Sten", "Jean", "Spar" })
    lead("Spar")
    goto_map(0x180)
    say(1)
    talk_near(39, 28, 3)
    scene(function() return S(0xAB) end, 3000)
  end },
  { "the tower of memory", function() return map() == 0x38 or S(0xA8) end, function()
    goto_map(0x10) talk_to_all()                       -- the child on the right asks for the tower (N10)
    goto_map(0x58)
    take(links(0x58)[3])                               -- and where the third town was it stands now
  end },
  { "Aruhamel", function() return S(0xA8) end, function()
    say(1)
    talk_to_all()                                      -- an old man leads on for 100 coins
    heal_up(0.8)
    goto_map(0x37)
    talk_to_all()
    scene(function() return S(0xA8) end, 9000)
  end },
  { "out of the dream", function() return rd8(0x0C8D) >= 3 end, function()
    if map() == 0x37 then goto_place(0x38, 71, 51) end
    if map() == 0x38 then
      take(links(0x38)[10]) goto_place(0x38, 56, 25) take(links(0x38)[6]) take(links(0x38)[4]) take(links(0x38)[2])
      goto_map(0x58)
    end
    if map() ~= 0x180 then goto_map(0x116) say(1) talk_to_all() end
    scene(function() return rd8(0x0C8D) >= 3 end, 4000)
  end },
  { "fog in the valley", function() return S(0xA9) end, function() lead("Spar") goto_map(0x181) talk_to_all() end },
  { "SkyTower's lift", function() return S(0xAA) and map() ~= 0x63 end, function()
    goto_map(0x63)
    talk_near(23, 24, 3)
    say(1)
    talk_near(23, 24, 3)
    scene(function() return map() == 0x62 end, 2000)
  end },
  { "the wind shaman", function() return S(0xAC) end, function()   -- three minutes of air: the short way
    for _, p in ipairs{ { 0x60, 23, 115 }, { 0x60, 29, 55 }, { 0x60, 125, 89 }, { 0x60, 21, 28 }, { 0x5F, 66, 23 } } do goto_place(p[1], p[2], p[3]) end
    goto_place(0x61, 22, 26)
    talk_near(23, 21, 3)
    scene(function() return S(0xAC) end, 3000)
  end },
  { "FarmTown", function() return map() == 0x13 or S(0xA0) end, function()
    goto_map(0x62)
    say(1)
    talk_near(39, 34, 3)
    scene(function() return map() ~= 0x62 end, 1500)
    goto_map(0)
    goto_map(0x13)
  end },
  { "Rand's mother", function() return S(0xA0) end, function()
    goto_by_day(0x13)
    change_party(FARM[1], FARM[2], { "Ryu", "Rand", "Jean", "Sten" })
    lead("Rand")
    goto_map(0x101) scene(nil, 900) goto_map(0x13) goto_place(0x101, 37, 30)
    take(links(0x101)[1])
    scene(function() return S(0xA0) end, 4000)
  end },
  { "clear the field", function() return S(0xA1) end, function()
    for _, o in ipairs{ { 38, 20 }, { 35, 23 }, { 33, 22 }, { 36, 21 }, { 34, 20 }, { 38, 22 } } do hit(o[1], o[2]) end
  end },
  { "Daisy is content", function() return S(0xA2) end, function() take(links(0x13)[3]) scene(nil, 600) talk_to_all() end },
  { "pray at Namanda", function() return S(0xA5) and S(0xA3) end, function()
    goto_map(0x182) talk_to_all()
    goto_map(0x184) take(links(0x184)[2])
    say(1)                                             -- 100 coins
    talk_near(87, 23, 4)
  end },
  { "the messenger of St. Eva", function() return chapter() >= 7 end, function()
    goto_map(0)                                        -- a ledge parts the cave from the town: Jean hops west over it at 46,134
    goto_map(0x13)
    goto_place(0x101, 37, 30) take(links(0x101)[2])
    lead("Rand")
    talk_near(35, 22, 3)
    scene(function() return chapter() >= 7 end, 9000)
  end },
}
