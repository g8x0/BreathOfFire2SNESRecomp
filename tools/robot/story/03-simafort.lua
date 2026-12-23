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
local function door(i) local ok = take(links(map())[i]) if not free() then talk_out(9000, 120) end return ok end
-- SimaFort: the boat at the pier behind the castle.
local function boat_out()
  if map() == 0 then return end
  goto_map(0xF) take(links(0xF)[6]) meet(45, 27, 3, 400)
end
-- Up to the roof through the prince's room: the switch beside the picture moves it away from a door.
local function roof()
  if map() == 0xE then return end
  goto_map(0xF4) talk_out()
  on_tile(21, 20) frames(10) face(1) press("A", 3, 150)
  take(links(0xF4)[1]) goto_map(0xE) talk_out()
end
-- The buckets of the windmill: from x, y towards d, whenever one comes by.
local function bucket(x, y, d)
  local m = map()
  on_tile(x, y)
  for _ = 1, 20 do
    if map() ~= m then break end
    if free() then face(d) press("A", 3, 60) else frames(20) end
  end
  frames(500) settle() talk_out()
end
-- From the foot of the windmill to the sewers. The gate is no door of the list: a step up at 19, 52.
local function sewers()
  if map() == 0xFC then goto_map(0xF6) end
  if map() == 0xF6 then
    on_tile(19, 54) for _ = 1, 4 do if map() == 0xF6 then press("Up", 20, 30) end end
    settle() talk_out(30000, 400) heal_up(0.8)
  end
end
local function pixel_walk(x, y)
  for _ = 1, 40 do
    local a, b = (rd16(0x1006) - 8) // 16, (rd16(0x1009) - 12) // 16
    if a == x and b == y then return true end
    if not free() then return false end
    press(b ~= y and (b < y and "Down" or "Up") or a < x and "Right" or "Left", 6, 14)
  end
end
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
  { "a kiss for the frog", function() return S(0x46) or joined(IDS.Jean) end, function()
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
  { "beat the Wildcat", function() return S(0x58) end, function()
    heal_up(0.9)                                          -- weapons and armour are handed in at the door
    if map() ~= 0x53 then
      goto_map(0x54)
      for _, r in ipairs{ { 23, 26, 9 }, { 55, 26, 7 }, { 87, 26, 5 }, { 119, 26, 3 } } do      -- in each room a notice wants something
        if map() == 0x54 and near(r[1], r[2], 1) then say(1) meet(r[1], r[2], 1, 60) door(r[3]) end
      end
      if map() == 0x54 then door(1) end
    end
    heal_up(0.9) meet(23, 20, 2, 300)
  end },
  { "forgive the cook", function() return S(0x5B) end, function()
    goto_map(0x10B)
    say(1, 2, 2, 1, 1) meet(20, 22, 1, 300)
    goto_map(0) talk_out()                                -- on the way out everybody gets the gear back
  end },
  { "Jean's castle and his sister", function() return S(0x46) end, function()
    if not S(0x44) then goto_map(0xF) goto_map(0xF5) talk_out(20000, 400) end     -- at night the gate is shut: the guard lets them sleep
    goto_map(0xF) talk_out(30000, 900)
  end },
  { "beat the jailer", function() return S(0x4D) end, function()
    goto_map(0xF8) talk_out(20000, 200) heal_up(0.8)      -- under water and up from the kitchens
    for _ = 1, 3 do if not S(0x4D) then say(1) meet(20, 21, 2, 700) end end
  end },
  { "the ring in the restaurant", function() return S(0x5D) end, function()
    boat_out()
    if map() ~= 0x57 then
      goto_map(0x6F) change_party(39, 37, { "Ryu", "Katt", "Sten", "Rand" })
      goto_map(0x10B, 90)
      for _ = 1, 4 do                                     -- the witch sits in the toilet, and the ring is down there
        if map() ~= 0x10B then break end
        if pos() < 45 then door(1) end
        meet(53, 23, 1, 300)
        if on_tile(52, 22) then say(1) frames(20) face(1) press("A", 3, 60) talk_out(20000, 300) end      -- into it
      end
    end
    for _ = 1, 8 do                                       -- the ring floats from place to place
      if has_key(9) or map() ~= 0x57 then break end
      for _, s in ipairs(people()) do try_talk(s) talk_out(20000, 300) end
    end
    goto_map(0) talk_out()
  end },
  { "two rings and a contest", function() return S(0x5E) end, function()
    if map() == 0 then on_tile(48, 58) meet(49, 57, 2, 300) end      -- the boat
    goto_map(0xF8) talk_out(20000, 300)
    meet(20, 21, 2, 900) talk_out(30000, 900)
  end },
  { "a key from the guard on the roof", function() return S(0x7F) end, function()
    if not S(0x1C) then roof() say(1) meet(57, 79, 1, 400) end
    if not S(0x1D) then goto_map(0xEC) say(1) meet(34, 27, 2, 400) end      -- his girl
    roof() say(1) meet(57, 79, 2, 600)
  end },
  { "catch the worm", function() return S(0x7B) end, function()
    if map() == 0xE or not (map() == 0xFC or map() == 0xF6 or map() == 0x45 or map() == 0x46) then
      if map() ~= 0xE then roof() end
      goto_map(0xF7) bucket(20, 25, 2)                    -- down in the left bucket
    end
    sewers()
    if map() == 0x45 then heal_up(0.8) door(6) door(2) end
    for _, p in ipairs{ { 60, 23 }, { 38, 24 }, { 33, 32 }, { 33, 38 }, { 35, 39 } } do      -- the fly tells how to get at the worm
      if map() == 0x46 and not S(0x7C) then on_tile(p[1], p[2]) talk_out(20000, 300) end
      if p[2] == 32 then heal_up(0.9) end
    end
    talk_out(20000, 900)
  end },
  { "catch the cockroach", function() return S(0x77) end, function()
    if map() == 0x46 then door(1) end
    if not S(0x78) then
      goto_map(0x47)
      for _ = 1, 8 do if map() == 0x47 then heal_up(0.8) door(1) end end      -- small ones attack all the way
    end
    heal_up(0.9)
    for _ = 1, 5 do if not S(0x77) then meet(23, 55, 2, 400) end end
  end },
  { "catch the gold fly", function() return S(0x5F) end, function()
    heal_up(0.9) if map() == 0x45 then door(15) end
    on_tile(119, 58) talk_out(20000, 300)
    for _ = 1, 3 do if not S(0x5F) then meet(119, 55, 2, 300) end end
  end },
  { "bring it all to Jean", function() return S(0x7E) end, function()
    if map() >= 0x45 and map() <= 0x48 then goto_map(0xF6) end
    if map() == 0xF6 then goto_map(0xFC) end
    if map() == 0xFC then bucket(29, 41, 4) end           -- and up in the right one
    goto_map(0xF0) talk_out() meet(19, 26, 2, 900)
  end },
  { "eat every dish", function() return S(0x48) end, function()
    if rd8(0x0C8D) ~= 0x1B then goto_map(0xED) meet(22, 41, 2, 900) end      -- the guard at the door lets it begin
    for _ = 1, 12 do if rd8(0x0C8E) < 6 then talk_out(30000, 900) end end
    -- In this scene the tile numbers of the party stand still: go by the pixels. The dishes lie along the left side.
    pixel_walk(24, 28) pixel_walk(20, 28)
    for _ = 1, 3 do
      for y = 28, 35 do
        if S(0x48) then return end
        if pixel_walk(20, y) then press(y == 28 and "Up" or "Right", 4, 16) press("A", 3, 40) talk_out(30000, 200) end
      end
    end
  end },
  { "beat Kuwadora", function() return S(0x75) end, function()
    if map() == 0xED then                                 -- still by the pixels: along the table and out at the top
      pixel_walk(20, 28) pixel_walk(22, 28)
      for _ = 1, 12 do if map() == 0xED then press("Up", 12, 30) end end
      settle()
    end
    if map() ~= 0x44 then
      heal_up(0.9) goto_map(0xF6)
      if not N(0x26) then on_tile(21, 25) frames(8) face(1) press("A", 3, 120) settle() end      -- the arrow in the closet: the seat goes down
    end
    goto_map(0x44) door(2) heal_up(0.95)
    if on_tile(71, 41) then meet(71, 36, 2, 900) end
    talk_out(30000, 900)
  end },
  { "the King's thanks", function() return S(0x74) end, function()
    if map() == 0x44 then door(3) end
    talk_out(30000, 600)
  end },
  { "a thief among the cockroaches", function() return chapter() >= 4 end, function()
    goto_map(0xF2)
    for _ = 1, 8 do                                       -- she cries for help all the time, which can get in the way
      if chapter() >= 4 then break end
      if free() and near(29, 32, 0) then say(1) try_talk(near(29, 32, 0)) end
      talk_out(3000, 40)
    end
    talk_out(20000, 500)
  end },
  { "home to HomeTown", function() return map() == 2 end, function()
    boat_out()
    if map() == 0 and not route(2) then goto_map(0x6F) change_party(39, 37, { "Ryu", "Katt", "Sten", "Jean" }) end
    goto_map(2) lead("Ryu")                               -- the frog jumps the strait, Sten reaches across the river
  end },
}
