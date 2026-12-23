-- From Bow's flight (chapter 1, stage F: he hides in the Ruins) to the Coliseum: Rand, TagWoods, Baba's axe, the three fights
-- of the Coliseum, and back to the Ruins with Katt and Rand (chapter 2).
-- Honest run: Ryu is alone against Baba, Dir. HR and Katt; he needs about level 7 and a full bag of herbs. Rand takes all his
-- money before the fight with Katt, so it is spent on herbs before.
local function at(stage, step)                          -- the story of chapter 1 has come this far
  local s = rd8(0x0C8D)
  return chapter() > 1 or s > stage or (s == stage and rd8(0x0C8E) >= (step or 0))
end
local function door(to, tx)                             -- the door to this map that arrives at column tx
  for _, l in ipairs(links(map())) do if l.to == to and (not tx or l.tx == tx) then return take(l) end end
end
-- The person at a place, by where they stand: slots change from scene to scene.
local function manager() if map() ~= 0x86 or rd8(A_Y) < 23 or rd8(A_X) < 22 then goto_map(0x85) door(0x86, 23) end end
goals{
  { "hear Rand in Coursair", function() return S(0x07) end, function()
    goto_map(3)
    stock(0x01, 18)
    explore(function() return S(0x07) end, 40000)
  end },
  { "beat Baba in TagWoods", function() return S(0x08) end, function()
    goto_map(0x25)
    roam(function() return S(0x08) end, 60000)
  end },
  { "Dir. HR's interview", function() return at(0x10, 3) end, function()
    rest() stock(0x01, 18)
    goto_map(0x85) try_talk(0)
    goto_map(0x86) heal_up(0.8) try_talk(0)
  end },
  { "the manager's plan", function() return at(0x11) end, function()
    goto_map(0x85) try_talk(0)
    manager()
    if not at(0x11) then try_talk(1) end
  end },
  { "Rand and the antidotes", function() return at(0x12) end, function()
    rest() stock(0x01, 27)
    goto_map(0x80) door(0x82, 28)
    try_talk(0) loot()                                  -- the guard lets him at his pay; without it the way on stays shut
    door(0x84) talk_out(20000, 320)                      -- shut: Rand comes and goes for antidotes
    try_talk(1) try_talk(2)                              -- Katt, then Rand
    door(0x84) talk_out()
  end },
  { "beat Katt and save her", function() return S(0x0F) and joined(3) end, function()
    heal_up(0.9)
    if map() ~= 0x81 then door(0x81) talk_out() end
    for _ = 1, 400 do if in_battle() then break end if free() then press("Up", 20, 10) else press("A", 2, 10) end end   -- over the pole
    fight()
    for i = 1, 400 do press(i % 3 == 0 and "Up+A" or "Up", 4, 0) end                                                     -- Up: catch the needle for her
    talk_out(20000, 200)
  end },
  { "beat Augus", function() return S(0x12) and at(0x14, 0x13) end, function()
    try_talk(0)
    rest() stock(0x01, 18)
    manager() heal_up(0.9)
    try_talk(1) talk_out(30000, 320)
  end },
  { "Katt and Rand to the Ruins", function() return chapter() >= 2 end, function()
    goto_map(TOWNSHIP) try_talk(0)
    goto_map(0xAC) talk_out(20000, 320)
  end },
}
