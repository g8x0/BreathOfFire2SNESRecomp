-- Chapter 4, from HomeTown with the thief girl in tow: Bow is cleared, Kilgore's second job, Trout, the errand to Gate, and the
-- whale: Jean the frog goes down the river to W-Cape, Katt breaks what is in the way in there.
-- An honest run: Bow has been away since chapter 1 and is about ten levels behind; the others carry him here.
local function scene(done, cap)                        -- a long scene with pauses in which he seems to be free
  local f0 = emu.framecount()
  while not done() and emu.framecount() - f0 < (cap or 40000) do talk_out(30000, 320) end
  return done()
end
local STATUE = { 59, 51 }                              -- the Dragon God in HomeTown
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
}
