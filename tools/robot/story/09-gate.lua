-- Chapter 9, up to the open gate behind the dragon. Rough, played once with fast(), not as a whole.
-- After the bomb the Great Bird is gone: the way out of Gate is the flying township (08-grand-church.lua), or Jean's Warp.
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
local BESIDE_GATE, BY_COTLND = { 112, 88 }, { 52, 156 }  -- open ground, where the township comes down
local function sail(to)                                -- from anywhere in the township: to that ground, and out of it
  if map() == 0xB then take(links(0xB)[10]) end
  if map() == 0x1CB then take(links(0x1CB)[1]) quiet(2000) end
  if map() == 0x1CC then
    say(1) try_talk(0)
    for _ = 1, 300 do
      if mode() == 4 then press("A", 3, 20) else frames(20) end
      if map() == 0 then break end
    end
    frames(300)
  end
  for _ = 1, 400 do
    local x, y = pos()
    if x == to[1] and y == to[2] then break end
    local n = x ~= to[1] and math.abs(to[1] - x) or math.abs(to[2] - y)
    press(x < to[1] and "Right" or x > to[1] and "Left" or y < to[2] and "Down" or "Up", n > 3 and 15 * (n - 2) or 8, 8)
  end
  press("A", 4, 60) quiet(3000)
  take(links(0x1CC)[1]) take(links(0x1CB)[2])
end
local function leave() local l = links(0xB) take(l[#l]) end
local function board(from) at(from[1], from[2] + 1) press("Up", 14, 60) end
goals{
  { "a bomb under the dragon", function() return S(0xF0) end, function()
    sail(BESIDE_GATE) leave()
    goto_by_day(1) goto_map(0x2A, 3) take(links(0x2A)[1]) quiet()
    ask_all(function() return S(0xF0) end)
  end },
  { "the guard of CotLnd", function() return S(0xF3) end, function()
    goto_map(0, 6) board(BESIDE_GATE) sail(BY_COTLND) leave()
    goto_by_day(0x17) ask_all(function() return S(0xF3) end)
  end },
  { "the thief girl in his own room", function() return S(0xF1) end, function()
    goto_map(0, 4) board(BY_COTLND)
    goto_map(0x9F, 4) goto_map(0xA0, 3) goto_map(0xA2, 3) ask_all(function() return S(0xF1) end)
  end },
  { "she and the preacher at the dragon", function() return S(0xF2) end, function()
    goto_map(0xB, 6) sail(BESIDE_GATE) leave()
    goto_by_day(1) goto_map(0x2A, 3) take(links(0x2A)[1]) quiet()
    ask_all(function() return S(0xF2) end)
  end },
  { "Habaruku, and the gate is opened", function() return S(0xF5) end, function()
    heal_up(0.9)
    say(2, 1)                                                           -- 1 instead of 2 waits, and that is an ending
    try_talk(1) quiet(9000)
  end },
}
