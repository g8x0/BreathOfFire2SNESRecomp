-- Chapter 7, from Bleu to the end of Bando: Windia and Nina's trial (the Great Bird), Evrai and its sewers, CotLnd, the Thieves'
-- Tomb, Tiga, and the grave under Bando. Rough: each step has worked once, one after the other, with fast(); the file has not
-- been played as a whole.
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
local function smash(x, y, d, tx, ty)                   -- Katt breaks the rocks in a row
  lead("Katt") at(x, y)
  for _ = 1, 14 do
    local a, b = pos()
    if a == tx and b == ty then break end
    press(d, 14, 20) press("Y", 4, 60)
  end
  forget_ground()
end
-- The hall of statues: stones roll to and fro, one tile for each step that is taken. Pace once round, learn their ways, then go
-- where none of them will be.
local function past_stones(gx, gy)
  local way, slots = {}, {}
  for _, s in ipairs(people()) do local x, y = person(s) slots[#slots + 1] = s way[s] = { [0] = y * 256 + x } end
  local n = 84
  for i = 1, n do
    step(i % 2 == 1 and "Right" or "Left") frames(16)
    if not free() then return false end
    for _, s in ipairs(slots) do local x, y = person(s) way[s][i] = y * 256 + x end
  end
  local period = {}
  for _, s in ipairs(slots) do
    for p = 1, 42 do
      local same = true
      for i = 0, n - p do if way[s][i] ~= way[s][i + p] then same = false break end end
      if same then period[s] = p break end
    end
  end
  local function at(s, t) return period[s] and way[s][t % period[s]] or way[s][n] end
  local x0, y0 = pos()
  local from, q, h, last = { [n * 65536 + y0 * 256 + x0] = 0 }, { n * 65536 + y0 * 256 + x0 }, 1, nil
  local D = { { "Up", 0, -1 }, { "Right", 1, 0 }, { "Down", 0, 1 }, { "Left", -1, 0 } }
  while h <= #q and not last do
    local k = q[h] h = h + 1
    local t, y, x = k >> 16, (k >> 8) & 255, k & 255
    for i = 1, 4 do
      local a, b = x + D[i][2], y + D[i][3]
      local g = b * 256 + a
      local nk = (t + 1) * 65536 + g
      if not from[nk] and t < n + 160 and ((a == gx and b == gy) or can_stand(terrain(a, b))) then
        local clear = true
        for _, s in ipairs(slots) do if at(s, t + 1) == g or at(s, t) == g or at(s, t + 2) == g then clear = false break end end
        if clear then from[nk] = i q[#q + 1] = nk if a == gx and b == gy then last = nk break end end
      end
    end
    if h % 24 == 0 then THINKING = emu.framecount() emu.frameadvance() end
  end
  if not last then note("no way past the stones") return false end
  local steps = {}
  while from[last] ~= 0 do
    local i = from[last]
    table.insert(steps, 1, D[i][1])
    last = last - 65536 - (D[i][3] * 256 + D[i][2])
  end
  for _, d in ipairs(steps) do step(d) frames(10) if not free() or map() ~= 0x5D then return map() ~= 0x5D end end
  return true
end
local FARM, WINDIA = { 41, 43 }, { 37, 49 }              -- the Dragon God in FarmTown and in Windia
goals{
  { "Bleu joins", function() return joined(IDS.Bleu) end, function()
    if not N(0x3C) then goto_map(0x130) try_talk(1) quiet() end
    goto_map(0x90) try_talk(4) quiet()
  end },
  { "the King of Windia", function() return S(0xC4) and S(0xC0) end, function()
    if not S(0xC2) then
      goto_map(0x13) change_party(FARM[1], FARM[2], { "Ryu", "Spar", "Rand", "Nina" }) lead("Spar")
      goto_by_day(4) change_party(WINDIA[1], WINDIA[2], { "Ryu", "Nina", "Bleu", "Rand" }) lead("Nina")
      try_talk(4) quiet()
    end
    if not S(0xC3) then goto_map(0xAF) quiet() end
    goto_map(0xB9) ask_all(function() return S(0xC4) end) quiet()
    goto_map(0xB6) quiet()
  end },
  { "Nina's trial", function() return S(0xC1) end, function()
    if map() ~= 0x5D and map() ~= 0x5E then
      goto_map(0x5C) goto_map(0x185) say(1) try_talk(0) quiet()        -- Nina alone from here
    end
    if map() == 0x5D then past_stones(39, 19) quiet() end
    try_talk(0) quiet()
  end },
  { "the Great Bird", function() return S(0xC8) end, function()
    if map() == 0x5E then goto_map(0x5D) end
    if map() == 0x5D then past_stones(39, 33) say(1) try_talk(0) quiet() end
    if not S(0xC6) then goto_map(0xB9) try_talk(0) quiet() end
    if not S(0xC7) then goto_map(0xB4) quiet() end
    goto_map(0x5B) scene(function() return S(0xC8) end)
  end },
  { "through the sewers of Evrai", function() return S(0xCE) end, function()
    goto_map(0x1B) goto_map(0x11A) try_talk(0) quiet()
    if not S(0xC5) then goto_map(0x1B) goto_map(0, 1) quiet() end      -- the way out is barred
    goto_map(0x11A) try_talk(0) quiet()
    at(21, 22) say(1) press("Up", 8, 60) quiet()
  end },
  { "CotLnd", function() return S(0xCA) end, function()
    goto_map(0) goto_map(0x13) change_party(FARM[1], FARM[2], { "Ryu", "Katt", "Rand", "Nina" })
    goto_by_day(0x17) smash(33, 48, "Up", 33, 44) try_talk(0) quiet()
    goto_map(0x99) quiet()
  end },
  { "Patty in the tomb", function() return S(0xCB) end, function()
    if map() == 0x99 then goto_map(0x17) smash(33, 43, "Down", 33, 48) end
    if not S(0xDB) then
      goto_map(0x65) goto_map(0x67) quiet()                            -- the floor gives way
      if map() == 0x66 then take(links(0x66)[1]) end
      at(53, 30) try_talk(1) quiet() try_talk(1) quiet() try_talk(2) quiet()
    end
    take(links(map())[7]) try_talk(0) quiet()
  end },
  { "Tiga", function() return S(0xCD) end, function()
    goto_map(0) goto_by_day(0x17) smash(33, 48, "Up", 33, 44)
    say(1, 1) goto_map(0x99) quiet()
  end },
  { "under the graves of Bando", function() return S(0xD4) end, function()
    if not S(0xD3) then
      goto_map(0) goto_map(0x13) change_party(FARM[1], FARM[2], { "Ryu", "Rand", "Bleu", "Nina" })
      goto_map(0x19) goto_map(0x129) say(1) ask_all(function() return S(0xD3) end)
    end
    take(links(0x129)[1]) try_talk(0) quiet()
  end },
  { "the grave keeper", function() return S(0xD6) and S(0xDE) end, function()
    if not S(0xD6) then
      goto_map(0x192)
      at(31, 25) press("Up", 14, 2)                                    -- four tiles on the arrows, then off
      local n, last = 0, 1
      for _ = 1, 3000 do
        frames(1)
        local s = rd8(0x0C8E)
        if s == 2 and last ~= 2 then n = n + 1 if n == 3 then break end end
        last = s
      end
      frames(140)
      try_talk(4) quiet()
      goto_map(0x193) goto_map(0x194)
      for _, i in ipairs{ 4, 5, 6 } do take(links(map())[i]) end
      try_talk(0) quiet()
    end
    try_talk(8) quiet()
  end },
  { "the way to the Grand Church", function() return S(0xD9) end, function()
    say(1, 1, 1) goto_map(0x129) scene(function() return S(0xD9) end)
  end },
}
