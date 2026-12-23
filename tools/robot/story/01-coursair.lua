-- From Bow's flight (chapter 1, stage F: he hides in the Ruins) to the Coliseum: Rand, TagWoods, Baba's axe.
local function step(n) return function() return chapter() > 1 or rd8(0x0C8E) >= n end end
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
}
