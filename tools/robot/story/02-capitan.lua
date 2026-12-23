-- Chapter 2: with Katt to HomeTown, Nina and the Joker gang (Mt. Rocko), Windia, Sten, and the well of Capitan.
-- Honest run: Ryu and Katt fight Joker (580 HP) with Nina at level 8; about level 9 and a full bag of herbs are needed.
local function at(stage, step)                          -- the story of chapter 2 has come this far
  local s = rd8(0x0C8D)
  return chapter() > 2 or s > stage or (s == stage and rd8(0x0C8E) >= (step or 0))
end
-- Talk to whoever stands within r tiles of x, y (slots change from scene to scene). hold: how long the scene may pause.
local function talk_near(x, y, r, hold)
  for _, s in ipairs(people()) do
    local a, b = person(s)
    if math.abs(a - x) + math.abs(b - y) <= (r or 2) then try_talk(s) talk_out(20000, hold or 60) return true end
  end
  return false
end
-- The turtles in the pool of the well: things in the object list that dive at one place and come up at another.
local function is_at(j, p) return rd8(A_OCC + j) >= 0x80 and rd8(A_OCC_POS + 2 * j) == p[1] and rd8(A_OCC_POS + 2 * j + 1) == p[2] end
local function we_at(p) local x, y = pos() return x == p[1] and y == p[2] end
-- From the tile `from` onto turtle j when it is at `on`. Then stay on it until it is at `off` (and turtle j2, if given, at `to`)
-- and step off in direction d2. True when that worked; a Creon on the way is fought.
local function ride(j, from, d, on, off, d2, j2, to)
  for _ = 1, 8 do
    if in_battle() or not free() then talk_out() heal_up() end
    if from then
      if walk(function(a, b) return a == from[1] and b == from[2] end, "the shore") == "there" then
        wait_until(function() return is_at(j, on) or not free() end, 6000, "a turtle")
        if free() then step(d) end
      end
    end
    if free() and (not from or we_at(on)) then
      for _ = 1, 9000 do
        if not free() then break end
        if we_at(off) and is_at(j, off) and (not j2 or is_at(j2, to)) then step(d2) frames(16) if not we_at(off) then return true end end
        emu.frameadvance()
      end
    end
  end
  return false
end
goals{
  { "meet Nina at the school", function() return at(2) end, function()
    goto_map(2) rest() stock(0x01, 18)
    goto_map(0x90)
    talk_near(36, 19, 2, 240)                            -- her teacher
    for _ = 1, 3 do if not at(2) then talk_near(36, 21, 2, 240) goto_map(0x8F) goto_map(2) end end
  end },
  { "into Mt. Rocko", function() return at(2, 2) end, function()
    goto_map(0x26) heal_up(0.8)
    talk_near(79, 41, 2)                                  -- the guard fights
  end },
  { "past the pirates", function() return at(3) end, function()
    if select(1, pos()) > 60 then for _, l in ipairs(links(0x26)) do if l.x == 90 then take(l) end end end
    say(4) talk_near(37, 36, 1)                           -- the nephew's name; a wrong one is another fight
    heal_up(0.8)
    talk_near(41, 24, 1)                                  -- he knows of a hole
    examine(44, 25) talk_out(20000, 150)
    if not at(3) then talk_near(41, 25, 2, 150) end
  end },
  { "beat Joker", function() return at(3, 0x14) and joined(4) end, function()
    goto_map(0x29)
    for _, l in ipairs(links(0x29)) do if l.tx == 46 and l.ty == 61 then take(l) end end
    heal_up(0.8)
    talk_near(49, 55, 1, 150)                             -- the guard
    heal_up(0.8)
    for i = 1, 24 do                                      -- the gang: the scene goes on when the right one is spoken to
      if at(3, 0x14) then break end
      local p = ({ { 49, 47 }, { 49, 49 }, { 48, 42 }, { 48, 47 }, { 50, 49 }, { 47, 47 } })[(i - 1) % 6 + 1]
      talk_near(p[1], p[2], i > 6 and 1 or 0, 320)
    end
  end },
  { "take Mina home to Windia", function() return at(5) end, function()
    talk_near(43, 43, 2, 150)
    goto_map(4) talk_out(20000, 320)
    for _ = 1, 3 do if not at(5) then goto_map(4) talk_out(20000, 320) end end
  end },
  { "Sten's magic show", function() return at(6) and joined(6) end, function()
    talk_near(39, 42, 1, 320)
    for _, s in ipairs(people()) do if not at(6) then try_talk(s) talk_out(20000, 320) end end
  end },
  { "Ray in the well of Capitan", function() return at(7) end, function()
    goto_map(7) rest() stock(0x01, 27)
    goto_map(0x50)
    talk_near(53, 52, 1, 200)                             -- two Creon
    if not at(6, 6) then talk_near(51, 50, 1, 200) end    -- Ray asks for help
    for _ = 1, 4 do if not at(7) then talk_near(51, 52, 1, 320) end end
    if not at(7) then goto_map(0x51) talk_out(20000, 320) end
  end },
  { "beat Terrapin", function() return S(0x2B) end, function()
    goto_map(0x52) heal_up(0.8)
    if not ride(4, { 26, 42 }, "Up", { 26, 41 }, { 26, 39 }, "Up") then return end
    if not ride(5, { 25, 37 }, "Up", { 25, 36 }, { 25, 34 }, "Up") then return end
    heal_up(0.8)
    if not ride(7, { 24, 32 }, "Up", { 24, 31 }, { 24, 29 }, "Right", 8, { 25, 29 }) then return end
    if not ride(8, nil, nil, nil, { 27, 29 }, "Up") then return end
    heal_up(0.9)
    talk_near(26, 27, 1, 200)
  end },
  { "save the villagers", function() return at(8) end, function()
    if map() == 0x52 then
      ride(8, { 27, 28 }, "Down", { 27, 29 }, { 25, 29 }, "Left", 7, { 24, 29 })
      ride(7, nil, nil, nil, { 24, 31 }, "Down")
      ride(5, { 25, 33 }, "Down", { 25, 34 }, { 25, 36 }, "Down")
      ride(4, { 26, 38 }, "Down", { 26, 39 }, { 26, 41 }, "Down")
    end
    goto_map(0x51) goto_map(0x50) talk_out(20000, 320)    -- the water rises and Ray holds it
    if not at(7, 0x20) then
      NO_LOOT = true roam(function() return map() ~= 0x50 end, 40000) NO_LOOT = nil
      goto_map(0x51) say(1) talk_near(25, 34, 1, 320)
    end
    goto_map(7) talk_out(20000, 320)
  end },
  { "Ray's blessing in the township", function() return at(9) end, function()
    goto_map(0) pole(143, 47, 2) lead("Ryu")              -- Windia lets nobody back through: Sten reaches across the river
    goto_map(TOWNSHIP) goto_map(0x9E) talk_out(20000, 320)
    if not at(8, 8) then
      goto_map(TOWNSHIP) talk_near(26, 24, 1) goto_map(0x9E)
      say(1, 5) talk_near(23, 27, 1, 320)                 -- Cure 2 for Nina
    end
    talk_near(21, 22, 1, 320)
    goto_map(TOWNSHIP) talk_out(20000, 320)
  end },
  { "Sana, Granny and the dragon", function() return S(0x30) end, function()
    if map() ~= 0xFB then
      goto_map(2) goto_map(0) pole(145, 47, 4) lead("Ryu")   -- from the HomeTown side: through Mt. Fubi, and Sten across the river
      goto_map(7) talk_near(30, 34, 1, 320)              -- Sana, in front of the inn
    end
    walk(function(x, y) return x == 23 and y == 24 end, "the circle")
    talk_out(30000, 800)
  end },
  { "a house for the Shamans", function() return chapter() >= 3 end, function()
    goto_map(7)
    for _, s in ipairs(people()) do if map() == 7 then try_talk(s) talk_out(20000, 320) end end   -- somebody sends him home
    talk_out(20000, 320)
  end },
}
