-- Chapter 5, from the Wise Tree: Tunlan understands nobody without the flute of Highfort, Sten's home. Rough: every step worked once,
-- typed in one after the other; this file as a whole has not been run. An honest run needs about level 24 for the Portal
-- (1530 HP, magic heals it) and herbs for Sten, who goes a long way alone.
local TUNLAN = { 50, 61 }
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
goals{
  { "nobody in Tunlan understands a word", function() return S(0x80) end, function()
    goto_by_day(0x14)
    talk_to_all()
  end },
  { "Sten comes home", function() return S(0x82) end, function()
    if not (in_party(6) and in_party(7)) then goto_by_day(0x14) change_party(TUNLAN[1], TUNLAN[2], { "Ryu", "Sten", "Nina", "Spar" }) end
    goto_map(0x1D)
    lead("Sten")
    walk(function(a, b) return a == 53 and b == 77 end, "the pole")
    scene(function() return S(0x81) end, 1500)
    pole(53, 77, 4)
    goto_map(0x1AB)
    scene(function() return S(0x82) end, 2000)
  end },
  { "the war room", function() return S(0x83) end, function() goto_map(0xC7) scene(function() return S(0x83) end, 3000) end },
  { "Trubo on the bridge", function() return S(0x85) end, function()
    talk_to_all()                                      -- Sten waits in the guard room
    goto_map(0xC5)
    scene(function() return S(0x85) end, 9000)
  end },
  { "Sten alone up to the princess", function() return S(0x86) end, function()
    goto_place(0x1E, 55, 71) pole(45, 70, 4)
    goto_place(0x1AA, 25, 26) pole(21, 25, 4) pole(22, 23, 2)
    goto_map(0x1B0)
    walk(function(_, b) return b <= 27 end, "the princess")
    scene(function() return S(0x86) end, 4000)
  end },
  { "the Portal", function() return S(0x88) end, function()
    goto_place(0x1AA, 91, 30) pole(89, 25, 4)
    heal_up(0.8)
    goto_map(0x1B1)
    walk(function(_, b) return b <= 21 end, "the force field")
    scene(function() return S(0x88) and free() end, 4000)
  end },
  { "Shupukay", function() return S(0x8A) end, function()
    heal_up(0.8)
    goto_place(0x1B3, 51, 60)
    talk_near(55, 54, 3)
    scene(function() return S(0x8A) end, 6000)
  end },
  { "the famous flute", function() return S(0x8B) and in_party(6) end, function()
    scene(function() return S(0x8B) end, 6000)
    goto_map(0x125)
    take(links(0x125)[5])                              -- Sten waits on the way out
    scene(function() return in_party(6) end, 2000)
  end },
  { "the queen's bed", function() return S(0x8C) end, function()
    goto_by_day(0x14)
    goto_place(0x107, 61, 38)
    talk_to_all()
  end },
  { "Gedd of Mount Maori", function() return S(0x8E) end, function()
    goto_map(0x12A)
    lead("Nina")                                       -- he listens to a girl only
    talk_to_all()
    scene(function() return S(0x8E) end, 2000)
  end },
  { "Gedd and the queen", function() return S(0x8F) end, function()
    goto_by_day(0x14)
    goto_place(0x107, 61, 38)
    talk_to_all()
    scene(function() return S(0x8F) end, 3000)
  end },
  { "the letter for the assistant", function() return S(0x90) end, function() goto_map(0x12A) talk_to_all() scene(function() return S(0x90) end, 2000) end },
  { "the right mushroom", function() return S(0x92) end, function()
    goto_map(0x2F) swing_to(37, 31)
    goto_place(0x2E, 40, 56) swing_to(53, 55)
    goto_place(0x2E, 56, 32) pole(38, 26, 2)
    walk(function(a, b) return a == 45 and b == 26 end, "the mushroom on the right")
    face(1) press("A", 3, 40)
    scene(function() return S(0x92) end, 3000)
  end },
  { "the mirror", function() return S(0x93) end, function() loot() end },
  { "into the queen", function() return S(0x94) end, function()
    goto_by_day(0x14)
    goto_place(0x107, 61, 38)
    say(1)
    talk_to_all()
    scene(function() return S(0x94) end, 2000)
  end },
  -- Two battles in each of fourteen rooms, whatever is met there ($5621 on: bit 7 and how many are left); room 19D has none.
  { "the fat in the queen", function() return S(0x9F) end, function()
    local function left(m) return rd8(0x5620 + m - 0x195 - (m > 0x19D and 1 or 0)) % 0x80 end
    local quiet = no_encounters
    encounters(true)
    for _, m in ipairs{ 0x196, 0x197, 0x198, 0x199, 0x19A, 0x19B, 0x19C, 0x19E, 0x19F, 0x1A0, 0x1A1, 0x1A2, 0x1A3, 0x1A4 } do
      while left(m) > 0 and not S(0x9E) do
        goto_map(m)
        heal_up(0.6)
        local x, y = pos()
        walk(function(a, b) return math.abs(a - x) + math.abs(b - y) >= 4 and terrain(a, b) ~= 4 end, "about")
      end
    end
    encounters(not quiet)
    scene(function() return S(0x9F) end, 6000)
  end },
  { "the therapy pillow", function() return chapter() >= 6 end, function() goto_map(0x10A) talk_to_all() end },
}
