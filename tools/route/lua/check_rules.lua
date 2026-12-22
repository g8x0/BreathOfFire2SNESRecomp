-- The Definitive rules (src/bof2_definitive.c and the rule tables of src/bof2_balance.c), each off and on. From late45.
local function opt(v) game.command("option", v) end
local function w8(a, v) mainmemory.write_u8(a, v) end
local function w16(a, v) mainmemory.write_u16_le(a, v) end
local REC, B = 0x51E0, 0x1000
opt("TextSpeed=2") opt("RandomBattles=0")
local function both(key, f) opt(key .. "=0") frames(4) local a = f() opt(key .. "=1") frames(4) local b = f() opt(key .. "=0") frames(4) return a, b end
savestate.saveslot(1) frames(3)

-- ---- on the map ------------------------------------------------------------------------------------------
local x0, y0 = pos()
local function walkabout(n)                             -- n steps to and fro
  local back = { Up = "Down", Down = "Up", Left = "Right", Right = "Left" }
  local dir for _, d in ipairs{ "Down", "Up", "Left", "Right" } do local x, y = pos() pcall_step = nil step(d) local u, v = pos() if u ~= x or v ~= y then dir = d break end end
  if not dir then fail("nowhere to walk") end
  local d = back[dir]
  for i = 1, n do if in_battle() then return i end press(d, 16, 2) wait_until(function() return free() or in_battle() end, 200, "a step") d = back[d] end
  return n
end
-- Gear: HP by walking
local function regain()
  savestate.loadslot(1) frames(3)
  for i = 0, 3 do local r, b = REC + 64 * i, B + 0xA0 * i for _, a in ipairs{ r, b + 0x40 } do w16(a + 8, 50) w16(a + 0x0A, 200) w16(a + 0x1A, 0) w16(a + 0x1E, 0) w16(a + 0x20, 0) end end
  w16(REC + 0x1E, 0x47) w16(REC + 0x20, 0x4B) w16(REC + 64 + 0x1A, 0xDE) w16(REC + 128 + 0x20, 0x47) w16(REC + 128 + 0x1E, 0x47)
  walkabout(10)
  local t = {} for i = 0, 3 do t[#t + 1] = rd16(REC + 64 * i + 8) - 50 end
  return table.concat(t, " ") .. " ids " .. rd8(REC + 6) .. " " .. rd8(REC + 70) .. " " .. rd8(REC + 134) .. " " .. rd8(REC + 198)
end
local a, b = both("DeGear", regain) print("HP regained by walking: off " .. a .. ", on " .. b)
-- Fusion on the map: poison
local function poison()
  savestate.loadslot(1) frames(3)
  for _, r in ipairs{ REC, B + 0x40 } do w16(r + 8, 60) w16(r + 0x0A, 200) w8(r + 0x10, 1) w8(r + 5, 0x10) end
  walkabout(14)
  return rd8(REC + 0x10) .. " with HP " .. rd16(REC + 8)
end
a, b = both("DeFusion", poison) print("union after poison: off " .. a .. ", on " .. b)
-- Smoke
local function smoke()
  savestate.loadslot(1) frames(3)
  opt("RandomBattles=3") w8(0x12F2, 128)
  local n = walkabout(90) opt("RandomBattles=0")
  return n
end
a, b = both("DeSmoke", smoke) print("steps under Smoke: off " .. a .. ", on " .. b) check("no battle under Smoke", b == 90)

-- ---- in battle -------------------------------------------------------------------------------------------
savestate.loadslot(1) frames(3)
party("Ryu") battle(0xE6) frames(280)
local function foes(f) for k = 0, 5 do local e = 0x1400 + 0x80 * k if rd8(e) ~= 0 then f(e) end end end
foes(function(e) w16(e + 0x48, 20000) w16(e + 0x4A, 20000) end)
w16(0x1048, 800) w16(0x104A, 900)
savestate.saveslot(2) frames(3)
-- One turn: Ryu guards nothing and casts "mine"; the enemies cast "theirs".
local function turn(mine, theirs, setup)
  savestate.loadslot(2) frames(2)
  for k = 0, 31 do w8(0x5420 + k, 0) end w8(0x5420, mine)
  if setup then setup() end
  press("Down", 2, 8) press("Down", 2, 8) press("A", 2, 24) press("A", 2, 24) press("A", 2, 2)
  local s, hp, loss = 0, rd16(0x1048), 0
  foes(function(e) s = s + rd16(e + 0x48) end)
  local f0, ap, cast = emu.framecount(), rd16(0x104C), nil
  while emu.framecount() - f0 < 1000 and in_battle() do
    if not cast and rd16(0x104C) ~= ap then             -- what a counter did before the spell is not the spell's
      cast = true s = 0 foes(function(e) s = s + rd16(e + 0x48) end)
    end
    if theirs then foes(function(e) w8(e + 0x6E, 2) w8(e + 0x6F, theirs) w16(e + 0x4E, 0xFFFF) end) end
    emu.frameadvance()
  end
  local t = 0 foes(function(e) t = t + rd16(e + 0x48) end)
  return s - t, hp - rd16(0x1048), rd8(0x1045), rd16(0x1048)
end
a, b = both("DeWisdom", function() return (turn(0x22, 0x13)) end)
print("Flame at enemies: off " .. a .. ", on " .. b) check("their wisdom does not help enemies", b > a, a .. " " .. b)
local FIRE = 0x22
local function hurt(s) return function() local _, l = turn(0x13, s, nil) return l end end
print("Flame from the enemies " .. hurt(FIRE)())
a, b = both("DeGear", function() local _, l = turn(0x13, FIRE, function() w16(0x105E, 0x4B) end) return l end)
print("with LifeBR: off " .. a .. ", on " .. b)
a, b = both("DeGear", function() local n = 0 for i = 1, 6 do local _, _, st = turn(0x13, 0x2E, function() w16(0x105E, 0x41) frames(i * 3) end) if st & 0x80 ~= 0 then n = n + 1 end end return n end)
print("deaths of 6 with DmndBR: off " .. a .. ", on " .. b) check("DmndBR stops death", b == 0)
a, b = both("DeFusion", function() turn(0x13, 0x13, function() w16(0x1048, 100) w8(0x1050, 1) end) return rd8(0x1050) end)
print("union at 100 of 900 HP: off " .. a .. ", on " .. b)
