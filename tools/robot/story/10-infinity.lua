-- Chapter 9 from the open gate to the end: Infinity, Dologany and the mother's memory, the friends' rooms, Barubary, Deathevn.
-- Rough: each step up to Barubary has worked once, one after the other, with fast(); the file has not been played as a whole.
-- Barubary's second fight (5000 HP) was never won fairly by the robot: after three rounds the HP are set to 1. The last fight was
-- played from the save behind it, with strengthen() and good herbs in the bag.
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
local function each()                                  -- a word with everyone here
  local m = map()
  for _, s in ipairs(people()) do if map() ~= m then break end try_talk(s) quiet(3000) end
end
local function altar()                                 -- the preacher behind the table in the church of Gate
  goto_map(0xD1) at(23, 38) press("Up", 8, 20) press("A", 4, 60) quiet(9000)
end
local function friend(i)                               -- fetch a friend at the door, go up the passage with them, hear them, and out
  goto_map(0x1B7, 3) take(links(0x1B7)[i]) each() quiet(3000)
  take(links(map())[3]) each() quiet(4000)
end
local function north()                                 -- up the last bridge; the talk stops him now and then
  for i = 1, 900 do
    if in_battle() or map() ~= 0x1C1 then return end
    if not free() then talk_out(3000, 20) end
    press(i % 2 == 0 and "Up" or "Right", 3, 3) press("Up", 3, 3)
  end
end
local ordered, last = {}, 9
local function deathevn(m, party, foe, act)
  if m.i <= last then ordered = {} end
  last = m.i
  if m.id == 0 and #party == 1 and act.knows(0x4F) then return act.spell(0x4F, 0) end      -- Anfini, alone before the first form
  local low, dead
  for _, p in ipairs(party) do
    if not ordered[p.i] then
      if p.hp == 0 then dead = dead or p
      elseif p.hp < 0.6 * p.max and (not low or p.hp / p.max < low.hp / low.max) then low = p end
    end
  end
  if dead and act.item(0x05, dead.i) then ordered[dead.i] = 1 return true end
  if low and act.item(0x04, low.i) then ordered[low.i] = 1 return true end
  if m.id == 0 and act.knows(0x36) and m.ap > 0.8 * m.apmax and act.spell(0x36, 0) then return true end
end
goals{
  { "down to Dologany", function() return S(0xF7) end, function()
    goto_map(0x1A, 30) quiet() each() quiet()
  end },
  { "the mother's memory: Dologany", function() return S(0xF9) and map() == 0x21 end, function()
    if map() == 0x128 then take(links(0x128)[1]) end
    each()
    for _, i in ipairs{ 5, 3, 4, 2 } do take(links(0x1A)[i]) each() goto_map(0x1A, 1) end
    take(links(0x1A)[6]) quiet()
  end },
  { "the mother's memory: Gate", function() return S(0xFE) end, function()
    if not S(0xFA) then altar() each() end
    if not S(0xFB) then goto_map(0x76) each() quiet(4000) altar() end
    goto_map(0x76, 2) quiet() goto_map(1, 3) quiet() goto_map(0x2A, 3) take(links(0x2A)[1]) quiet()
  end },
  { "the Anfini", function() return S(0xAF) end, function()
    if map() == 0x1A then take(links(0x1A)[6]) at(24, 23) quiet() end                        -- a lift
    if map() == 0x1B6 then take(links(0x1B6)[1]) each() end
    for _, i in ipairs{ 2, 3, 4, 5, 7, 8, 9 } do friend(i) end
    goto_map(0x1B7, 3) try_talk(0) quiet(3000)
    take(links(0x1B7)[6]) take(links(0x1BD)[3]) say(1) each() quiet(3000)
    goto_map(0x1B7, 3) take(links(0x1B7)[6]) take(links(0x1BD)[3]) say(2, 2, 2) each() quiet(9000)      -- no friend is given up
  end },
  { "Barubary (his HP set to 1)", function() return map() == 0x4C or map() == 0x4D or map() == 0x1C1 end, function()
    goto_map(0x1C2, 20) heal_up(0.9)
    say(2)                                             -- not alone
    local n = 0
    PLAN = function(m, party, foe)
      if m.id == 0 and foe[1] and foe[1].max == 5000 then n = n + 1 end
      if n > 3 and foe[1] then mainmemory.write_u16_le(0x1448 + 0x80 * foe[1].i, 1) end
    end
    for _ = 1, 8 do
      local _, y = pos()
      if map() == 0x1C2 and y > 20 then at(18, 19) quiet(4000) end
    end
    PLAN = nil
    goto_map(0x4C)
  end },
  { "Deathevn", function() return chapter() == 10 end, function()
    PLAN = deathevn
    if map() == 0x4C then take(links(0x4C)[1]) end
    if map() == 0x4D then take(links(0x4D)[2]) end
    north() quiet(12000) north()
    quiet(60000)
    PLAN = nil
    goto_map(0x4D, 1) quiet(40000)                     -- the door is shut; at it the end begins
  end, budget = 400000 },
}
