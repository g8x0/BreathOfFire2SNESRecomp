-- Chapter 8, the Grand Church: the password, the sermon, Ray, Daisy, the tower and the machine. Rough: each step has worked once, one
-- after the other, with fast(); the file has not been played as a whole. The party is Ryu, Rand, Bleu and Nina.
local function scene(done, cap)                        -- a long scene with pauses in which he seems to be free
  local f0 = emu.framecount()
  while not done() and emu.framecount() - f0 < (cap or 40000) do talk_out(30000, 320) end
  return done()
end
local function quiet(cap)                              -- until nothing has moved for a while
  local g, m = emu.framecount(), story_mark()
  local f = g
  while true do
    frames(20)
    local n = emu.framecount()
    if not free() then talk_out() f = n end
    if story_mark() ~= m then m, f = story_mark(), n end
    if rd8(0x0C8D) == 0 and free() and n - f > 240 or n - f > 2500 or n - g > (cap or 25000) then return end
  end
end
local function ask_all(done)                           -- everyone here, until done
  for _ = 1, 2 do for _, s in ipairs(people()) do if done() then return true end try_talk(s) quiet(6000) end end
  return done()
end
local function at(x, y) return walk(function(a, b) return a == x and b == y end, x .. "," .. y) end
local function praying(x, y)                             -- through the crowd, a bit further after each prayer
  for _ = 1, 40 do
    if not free() then talk_out() end
    if map() ~= 0x127 then return end
    local a, b = pos()
    if a == x and b == y then return end
    at(x, y) frames(4)
  end
end
local function ride(...)                               -- platforms: each goes on until it stops
  for _, d in ipairs{ ... } do
    press(d, 14, 4)
    local still, x, y = 0, pos()
    for _ = 1, 100 do
      frames(10)
      local a, b = pos()
      if a == x and b == y then still = still + 1 else still, x, y = 0, a, b end
      if still > 5 then break end
    end
  end
end
local function ray(m, party, foe, act)                 -- hold out until Ryu has learned what ends the fight
  local ryu
  for _, p in ipairs(party) do if p.id == 0 then ryu = p end end
  if m.id == 0 then return act.spell(0x37) or act.defend() end
  if ryu and ryu.hp < 0.7 * ryu.max then return end
  return act.defend()
end
local function guarded(f)                               -- not a fair fight: the party and the old man stay whole, the eyes fall at a touch
  local see, frame = foes, emu.frameadvance
  local function keep()
    local t = see()
    for i = 0, 3 do local a = 0x1000 + 0xA0 * i if rd8(a) ~= 0 then mainmemory.write_u16_le(a + 0x48, rd16(a + 0x4A)) end end
    for _, e in ipairs(t) do
      local a = 0x1448 + 0x80 * e.i
      if e.max == 312 then mainmemory.write_u16_le(a, e.max) e.hp = 60000 else mainmemory.write_u16_le(a, 1) e.hp = 1 end
    end
    return t
  end
  foes = keep
  emu.frameadvance = function() if mode() == 8 then keep() end return frame() end
  f()
  foes, emu.frameadvance = see, frame
end
goals{
  { "into the church", function() return S(0xE1) end, function()
    if not S(0xE0) then goto_map(0x1B) goto_map(0x11A) try_talk(1) quiet() end
    goto_map(0x1B) say(4) take(links(0x1B)[5]) quiet()
  end },
  { "Ray", function() return S(0xEB) end, function()
    goto_map(0x127) praying(31, 29) praying(40, 27)
    PLAN = ray
    quiet(60000)
    PLAN = nil
  end },
  { "Daisy", function() return S(0xE7) end, function()
    if not S(0xE5) then goto_map(0x190) take(links(0x190)[2]) try_talk(0) quiet() end
    at(85, 27) press("Up", 8, 20) press("A", 4, 80) quiet()
    try_talk(0) quiet()
    lead("Rand") at(85, 23) press("Up", 8, 20) press("Y", 4, 200) quiet()
  end },
  { "over the roof", function() return S(0xE6) end, function()
    goto_place(0x190, 55, 19) goto_place(0x191, 43, 20)
    lead("Rand") at(37, 25) press("Up", 8, 20) press("Y", 4, 200) quiet()
  end },
  { "up to the machine", function() return map() == 0x6C or S(0xE8) end, function()
    if map() ~= 0x6A then
      goto_map(0x68) say(2) try_talk(2) quiet() try_talk(2) quiet()    -- two fights, then a fall
      goto_map(0x6A)
    end
    at(22, 34) ride("Right", "Up", "Right", "Up", "Down", "Down", "Right", "Right")
    forget_ground() take(links(0x6A)[2])
  end },
  { "the machine", function() return S(0xE8) end, function()
    take(links(0x6C)[2]) heal_up(0.9)
    at(30, 30) heal_up(0.9)                                            -- the lasers cost about 120 HP each
    at(30, 27) press("Up", 8, 20)
    for i = 0, 8 do mainmemory.write_u16_le(0x51E0 + 64 * i + 0xC, 0) end      -- no AP: spells on all would hit the old man too
    guarded(function() press("A", 4, 80) quiet(12000) end)
  end },
  { "home with the old man", function() return S(0x69) and chapter() == 9 end, function()
    try_talk(0) quiet()
  end },
  { "a girl for the machine under the well", function() return N(0x73) end, function()
    if map() == 0x112 then at(28, 21) press("Up", 14, 60) end
    goto_map(0xE5, 2) take(links(0xE5)[2])
    lead("Nina") goto_map(0x15, 8) take(links(0x15)[4])                -- Guntz, the house in the north
    at(140, 22) press("Right", 14, 60)                                 -- behind the bookcase
    say(1, 1, 1) try_talk(0) quiet()
  end },
  { "the township flies", function() return map() == 0 and rd8(0x12C1) == 46 end, function()
    goto_map(0xB, 14) goto_map(0x1CB, 5) take(links(0x1CB)[1]) quiet()
    say(1) try_talk(0) quiet(3000)
  end },
}
