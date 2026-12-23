-- Chapter 4, from HomeTown with the thief girl in tow: Bow is cleared, Kilgore's second job, Trout, the errand to Gate, and the
-- whale: Jean the frog goes down the river to W-Cape, Katt breaks what is in the way in there. With the whale to Tunlan's circus,
-- where Spar is let go for an Uparupa (a cave on the sea, west of Coursair), and with Spar to the Wise Tree.
-- An honest run: Bow has been away since chapter 1 and is about ten levels behind; the others carry him here.
local function scene(done, cap)                        -- a long scene with pauses in which he seems to be free
  local f0 = emu.framecount()
  while not done() and emu.framecount() - f0 < (cap or 40000) do talk_out(30000, 320) end
  return done()
end
local STATUE = { 59, 51 }                              -- the Dragon God in HomeTown
local TUNLAN = { 50, 61 }                              -- and in Tunlan
local function tent()                                  -- to the chief of the circus: outside Tunlan, by day; 100 coins each time
  if map() == 0x10D then return end
  goto_by_day(0x14)
  goto_map(0)
  walk(function(a, b) return a == 104 and b == 118 end, "the tent")
  scene(function() return map() ~= 0 and free() end, 900)
  if map() ~= 0x10E then fail("not in the tent") end
  talk_near(19, 20, 2)
  take(links(0x10E)[1])
  take({ x = 23, y = 19, to = 0x12C })
  take({ x = 23, y = 17, to = 0x10D })
end
local function talk_to_all() for i = #people(), 1, -1 do if in_battle() then return end try_talk(people()[i]) end end
-- The Uparupa of the hole at x, y: the fruit goes before it, and he keeps six tiles away. The hole's object ($1700, 48 bytes each;
-- +2: 2 waits, 3 looks out, 4 eats, 5 has swallowed and can be caught, 1 is gone) says when to run. A player who is too late starts
-- his save again; so does this.
local function catch(x, y)
  local o
  for a = 0x1700, 0x19D0, 0x30 do if rd8(a + 1) == 0x16 and rd16(a + 6) // 16 == x and rd16(a + 9) // 16 == y - 1 then o = a end end
  if not o then return false end
  for try = 1, 8 do
    savestate.save(OUT .. "fruit.sav") frames(2)
    walk(function(a, b) return a == x and b == y end, "the hole")
    face(1)
    say(1) press("A", 3, 40) talk_out(3000, 20)
    walk(function(a, b) return math.max(math.abs(a - x), math.abs(b - y)) >= 6 end, "away from the hole")
    for _ = 1, 400 do if rd8(o + 2) == 3 then break end emu.frameadvance() end
    for _ = 1, 10 do
      if rd8(o + 2) < 3 then break end
      walk(function(a, b) return a == x and (b == y or b == y + 1) end, "the Uparupa")
      while rd8(o + 2) == 4 do emu.frameadvance() end
      face(1)
      say(2)                                           -- not free it: the chief wants it
      press("A", 2, 6)
      if not free() then scene(function() return has_key(0x10) end, 3000) break end
    end
    if has_key(0x10) then return true end
    savestate.load(OUT .. "fruit.sav") frames(30 + 7 * try)
  end
  return false
end
local function past(flag) return S(flag) or S(0x69) end
goals{
  { "hand the thief over at Trout's", function() return S(0x60) or S(0x62) end, function()
    goto_map(2)
    talk_near(52, 32)                                  -- the guard at Trout's door
    scene(function() return S(0x60) end, 4000)
  end },
  { "search Trout's house: Bow is free", function() return S(0x62) end, function()
    goto_map(0x98)
    for _, x in ipairs{ 40, 41 } do talk_near(x, 35, 3) end
    goto_map(0x9A) goto_map(0x98) goto_map(0x9B) goto_map(0x98)     -- the empty cellar last
    for _, x in ipairs{ 40, 41 } do if not S(0x62) then talk_near(x, 35, 3) end end
    scene(function() return S(0x62) end, 4000)
  end },
  { "dinner at Kilgore's", function() return past(0x69) or rd8(0x0C8D) == 3 and rd8(0x0C8E) >= 0xC end, function()
    goto_map(2)
    change_party(STATUE[1], STATUE[2], { "Ryu", "Bow", "Katt", "Sten" })
    heal_up(0.9)
    lead("Bow")
    goto_map(0x95)
    talk_near(25, 28)
    say(2, 1)                                          -- all of them go with Bow
    for _ = 1, 12 do
      if rd8(0x0C8D) == 3 and rd8(0x0C8E) >= 0xC then break end
      if map() == 0x95 and near(41, 30, 3) then try_talk(near(41, 30, 3)) end
      talk_out(30000, 320)
    end
  end },
  { "beat Trout", function() return S(0x69) end, function()
    goto_map(0x98)
    goto_map(0x9B) goto_map(0x98)                      -- the secret door opens when one comes out of the cellar
    scene(function() return S(0x63) end, 6000)
    heal_up(0.8)
    goto_map(0x9C)
    talk_near(20, 19)
    scene(function() return S(0x69) end, 60000)
  end },
  { "the errand to Gate", function() return S(0x6A) end, function()
    lead("Ryu")
    goto_map(0x8D)
    scene(function() return S(0x6A) end, 30000)
  end },
  { "down the river to W-Cape", function() return S(0x65) or map() == 0x3F end, function()
    goto_map(2)
    change_party(STATUE[1], STATUE[2], { "Ryu", "Katt", "Jean", "Bow" })
    goto_map(0x11)
    goto_map(0xFA)
    for _ = 1, 8 do                                    -- the father stands in the way up until he has said his thanks
      local up = links(0xFA)[1]
      if take(up) and map() == 0x11 then break end
      try_talk(2)
      frames(100)
    end
    take(links(0x11)[3])                               -- the hole behind the house
  end },
  { "into the whale", function() return S(0x66) end, function()
    goto_map(0x3F)
    goto_map(0x3B)                                     -- Katt breaks the boards over the hole
    talk_near(23, 33, 3)
    scene(function() return S(0x66) end, 6000)
  end },
  { "beat the doll in its stomach", function() return S(0x68) end, function()
    heal_up(0.8)
    if map() ~= 0x3C or select(2, pos()) < 33 then goto_place(0x3C, 55, 41) end
    for _ = 1, 3 do
      if S(0x68) then break end
      talk_near(55, 33, 3)                             -- first the words on it, then the fight
      scene(function() return S(0x68) end, 3000)
    end
  end },
  { "wake the whale", function() return N(0x0A) end, function()
    for _ = 1, 3 do
      if map() == 0 then break end
      if map() ~= 0x3C or select(2, pos()) > 32 then goto_map(0x3B) take(links(0x3B)[1]) end
      lead("Katt")
      if walk(function(a, b) return a == 23 and b == 29 end, "the uvula") == "there" then face(1) press("Y", 4, 60) end
      scene(function() return map() == 0 end, 6000)
    end
    scene(function() return N(0x0A) end, 6000)
  end },
  { "the whale bell", function() return has_key(0x0C) end, function()
    goto_map(0x111)
    talk_near(22, 21, 3)
    scene(function() return has_key(0x0C) end, 4000)
  end },
  { "Tunlan's circus: what the chief wants", function() return S(0x6D) or S(0x6B) end, function()
    tent()
    say(2, 1)
    talk_to_all()
    scene(function() return S(0x6D) end, 1500)
  end },
  { "a fruit for the Uparupa", function() return N(0x17) or S(0x6B) end, function()
    goto_place(0x2D, 70, 34)
    if map() ~= 0x2D then goto_map(0x2D) goto_place(0x2D, 70, 34) end
    talk_near(72, 27, 4)                               -- 200 coins for how it is done
    talk_near(74, 23, 4)                               -- 1000 for the fruit
    talk_near(72, 19, 4)
  end },
  { "catch the Uparupa", function() return has_key(0x10) or S(0x6B) end, function()
    goto_map(0x188)
    heal_up(0.7)
    catch(34, 24)                                      -- the right one of the eight holes
  end },
  { "beat the chief: Spar is free", function() return joined(7) end, function()
    heal_up(0.8)
    tent()
    say(2)                                             -- the money, the Uparupa, not yet
    talk_to_all()
    scene(function() return joined(7) end, 40000)
  end },
  { "Spar leads to the Wise Tree", function() return chapter() >= 5 end, function()
    goto_map(0x14)
    change_party(TUNLAN[1], TUNLAN[2], { "Ryu", "Sten", "Nina", "Spar" })
    lead("Spar")                                       -- the thick wood lets nobody else through
    goto_map(0x180)
    talk_near(39, 28, 3)
    scene(function() return chapter() >= 5 end, 6000)
  end },
}
