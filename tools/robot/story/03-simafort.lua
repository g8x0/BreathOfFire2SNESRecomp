-- Chapter 3: a house for the Shamans, the witch and the frog, SimaFort. Starts in the burnt house of Capitan.
local function at(stage, step) return chapter() > 3 or chapter() == 3 and (rd8(0x0C8D) > stage or rd8(0x0C8D) == stage and rd8(0x0C8E) >= (step or 0)) end
local function on_tile(x, y)                            -- a battle on the way is fought first
  for _ = 1, 6 do
    if walk(function(a, b) return a == x and b == y end, "a tile") == "there" then return true end
    talk_out() heal_up()
  end
end
-- Lifts and swimming turtles: things in the object list that carry whoever steps on them.
local function is_at(j, p) return rd8(A_OCC + j) >= 0x80 and rd8(A_OCC_POS + 2 * j) == p[1] and rd8(A_OCC_POS + 2 * j + 1) == p[2] end
local function we_at(p) local x, y = pos() return x == p[1] and y == p[2] end
-- From the tile `from` onto turtle j when it is at `on`. Then stay on it until it is at `off` (and turtle j2, if given, at `to`)
-- and step off in direction d2. True when that worked; a battle on the way is fought.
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
-- Talk to whoever is within r tiles of x, y. hold: how long the scene may pause.
local function meet(x, y, r, hold) if near(x, y, r or 1) then try_talk(near(x, y, r or 1)) talk_out(20000, hold or 60) return true end end
goals{
  { "a carpenter for the Shamans' house", function() return S(0x31) end, function()
    if map() ~= 7 and map() ~= 0xCE then goto_map(2) goto_map(0) pole(145, 47, 4) lead("Ryu") end
    goto_map(0xCE)
    say(1) meet(26, 27, 2)
    for _, s in ipairs(people()) do if not S(0x31) then say(1) try_talk(s) talk_out() end end
  end },
  { "into the witch's tower", function() return S(0x40) or S(0xCF) or S(0x41) or map() >= 0x31 and map() <= 0x35 end, function()
    lead("Ryu")                                           -- the gate wants the hero in front, and two won fights
    if map() == 7 or map() == 0xCE then                   -- the statue by the river north of Capitan carries them over
      goto_map(0x6D) walk(function(x, y) return x == 32 and y == 31 end, "the pier") talk_out(20000, 300)
    end
    if map() ~= 0x30 then goto_map(0x43) take(links(0x43)[4]) talk_out(20000, 300) heal_up(0.8) goto_map(0x30) end
    for _ = 1, 6 do meet(55, 37, 1, 300) end
  end },
  { "the witch's lifts and switches", function() return map() == 0x34 or map() == 0x35 or S(0x41) end, function()
    if map() ~= 0x33 then
      if map() ~= 0x32 or not route(0x33) then
        goto_map(0x32)
        if not route(0x33) then on_tile(51, 30) step("Up") frames(120) settle() step("Up") settle() end
      end
      goto_map(0x33)
    end
    take(links(0x33)[15])                                 -- by the side stairs to the switches
    for _, s in ipairs{ { 56, 39 }, { 56, 31 }, { 59, 29 }, { 56, 20 } } do   -- onto the middle one of three, the single one, again the
      on_tile(s[1], s[2]) frames(30) step("Up") frames(50)                    -- middle one, and the one at the very top; each from rest
    end
    on_tile(50, 26)
    goto_map(0x34)
  end },
  { "beat Nimufu", function() return S(0x41) end, function()
    if map() == 0x34 then
      ride(4, { 22, 20 }, "Down", { 22, 21 }, { 22, 23 }, "Down")
      ride(6, { 20, 25 }, "Down", { 20, 26 }, { 20, 29 }, "Down")
      goto_map(0x35)
    end
    heal_up(0.9)
    on_tile(55, 23) frames(60)                                       -- this switch opens the door
    take(links(0x35)[3]) talk_out(20000, 300)
  end },
  { "a kiss for the frog", function() return joined(IDS.Jean) end, function()
    if map() == 0x35 then
      goto_map(0x34)
      ride(6, { 20, 30 }, "Up", { 20, 29 }, { 20, 26 }, "Up")
      ride(4, { 22, 24 }, "Up", { 22, 23 }, { 22, 21 }, "Up")
      take(links(0x34)[1])                                -- a jump off the tower
    end
    lead("Nina") goto_map(0x43) talk_out()
    PARTY = { "Katt", "Nina", "Jean" }                    -- Jean swims
    for _ = 1, 4 do if not joined(IDS.Jean) and near(37, 46, 1) then meet(37, 46, 1, 700) end end
    talk_out(20000, 700)
    PARTY = nil
  end },
}
