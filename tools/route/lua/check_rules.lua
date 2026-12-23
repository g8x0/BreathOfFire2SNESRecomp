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
-- Enemies who cast by themselves. For each cast: HP lost, and whether Ryu fell. The dice are the same off and on.
local function cast_at(form, spell, gear, most)
  savestate.loadslot(1) frames(3) party("Ryu") w16(REC + 0x1E, 0) w16(REC + 0x20, 0) battle(form) frames(200)
  local casts, lost, falls, busy, f0 = 0, 0, 0, false, emu.framecount()
  while casts < most and emu.framecount() - f0 < 12000 do
    w16(0x105E, gear) w16(0x1060, 0)
    foes(function(e) w16(e + 0x48, 30000) w16(e + 0x4C, 900) end)
    local now = rd16(0x0F26) >= 0x1400 and rd8(0x0F42) == 4 and rd8(0x0F43) == spell
    if now and not busy then w16(0x1048, 900) w16(0x104A, 900) busy = true end
    if not busy then w16(0x1048, 900) w16(0x104A, 900) end
    if busy and not now then
      casts = casts + 1 busy = false
      if rd16(0x1048) == 0 or rd8(0x1045) & 0x80 ~= 0 then falls = falls + 1 break end
      lost = lost + 900 - rd16(0x1048)
    end
    if (emu.framecount() - f0) % 40 == 0 then press("A", 2, 2) end
    emu.frameadvance()
  end
  return lost, falls, casts
end
local n
a, b = both("DeGear", function() local l, _, c = cast_at(0x18, 0x0A, 0x4B, 3) n = c return l end)
print("Spark at LifeBR, " .. n .. " casts: off " .. a .. ", on " .. b) check("LifeBR halves it", b > 0 and b < a * 0.7)
a, b = both("DeGear", function() local _, f, c = cast_at(0xC9, 0x2E, 0x41, 12) print(c .. " casts of Death at DmndBR") return f end)
print("Ryu fell: off " .. a .. ", on " .. b) check("DmndBR stops death", b == 0)
savestate.loadslot(2) frames(3)
a, b = both("DeFusion", function() turn(0x13, 0x13, function() w16(0x1048, 100) w8(0x1050, 1) end) return rd8(0x1050) end)
print("union at 100 of 900 HP: off " .. a .. ", on " .. b)
-- ---- Boombada's teacher: who stands on his map, with 19 and with 20 lessons.
-- Flag 46 is the original's luck, 43 says he has taught it; both off here.
local function people()
  local t = {} for k = 0, 11 do local e = 0x1400 + 0x40 * k if rd8(e) ~= 0 then t[#t + 1] = string.format("%02X.%02X%02X", rd8(e + 0x0D), rd8(e + 0x3E), rd8(e + 0x3F)) end end
  return table.concat(t, " ")
end
local function teacher(n) return function() savestate.loadslot(1) frames(3) w8(0x502F, n) w8(0x55E8, 0) tp(0x13) return people() end end
local a19, b19 = both("DeBoombada", teacher(19)) local a20, b20 = both("DeBoombada", teacher(20))
print("teacher's map: " .. a20 .. " | " .. b20) check("19 lessons are not enough", a19 == b19 or b19 ~= b20) check("20 are", b20 ~= a20 or b20 ~= b19)
-- ---- Warp
savestate.loadslot(1) frames(3) to_world() frames(90)
savestate.saveslot(1) frames(3)
local function warp()
  savestate.loadslot(1) frames(3)
  for k = 0x5670, 0x567F do w8(k, 0xFF) end                -- been everywhere
  for i = 0, 8 do for k = 0, 31 do w8(0x5420 + 32 * i + k, 0) end w8(0x5420 + 32 * i, 0x1E) end
  frames(20) press("X", 3, 20) wait_until(function() return mode() == 6 end, 200, "menu") frames(170)
  for _, d in ipairs{ "Down", "A", "A", "A", "Down", "Down", "Down", "Down", "Down", "Down", "Right" } do press(d, 3, d == "A" and 90 or 40) end
  local on = game.command("option", "DeWarp") == "1"
  if PICS then game.command("shot", PICS .. "warp" .. (on and 1 or 0) .. ".bmp") frames(1) end
  press("A", 3, 400)
  if mode() == 6 then return "nothing there" end                  -- the fourteenth place is empty in the original
  wait_until(free, 900, "arriving") frames(120) if PICS then game.command("shot", PICS .. "arrived.bmp") frames(1) end
  local x, y = pos() for _, d in ipairs{ "Down", "Right", "Up", "Left" } do step(d) end
  return string.format("%X %d,%d", map(), x, y)
end
a, b = both("DeWarp", warp) print("fourteenth place of the Warp list: off " .. a .. ", on " .. b)
check("Dologany", a == "nothing there" and b == "1A 31,36")
