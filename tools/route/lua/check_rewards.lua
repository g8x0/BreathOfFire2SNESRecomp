-- Experience and zenny (src/bof2_rewards.c): the same battle at 1x and more. Start from late45 or 7_save.
local function opt(v) game.command("option", v) end
opt("TextSpeed=0") opt("RandomBattles=0")
local function r24(a) return rd16(a) + 65536 * rd8(a + 2) end
-- The number the results show: digits as text at $7E6500 (EXP) and $7E6540 (zenny), after a length byte.
local function shown(a)
  local s = ""
  for i = 1, 8 do local c = rd8(a + i) if c < 0x30 or c > 0x39 then break end s = s .. string.char(c) end
  return tonumber(s)
end
local function party_exp()
  local t, sum = {}, 0
  save_party()
  for i = 0, 3 do
    local a = 0x51E0 + 64 * i
    t[i] = { id = rd8(a + 6), level = rd8(a + 7), exp = r24(a + 0x2E), hp = rd16(a + 0x0A) }
  end
  return t
end
local function win(f, e, z, speed)
  savestate.loadslot(9) emu.frameadvance()
  opt("TextSpeed=" .. (speed or 0)) opt("ExpRate=" .. math.min(e - 1, 8)) opt("ZennyRate=" .. math.min(z - 1, 8))
  local before, purse = party_exp(), r24(A_ZENNY)
  battle(f)
  local exp, money
  local f0 = emu.framecount()
  while in_battle() do
    if emu.framecount() - f0 > 20000 then fail("battle did not end") end
    press("A", 3, 12)
    if rd8(0x1C80) ~= 0 and rd8(0x0F80) + rd8(0x0F81) > 0 and shown(0x6500) and shown(0x6540) then exp, money = shown(0x6500), shown(0x6540) end
  end
  wait_until(free, 900, "field after battle")
  local after = party_exp()
  local gained, line = 0, ""
  for i = 0, 3 do
    gained = gained + after[i].exp - before[i].exp
    line = line .. string.format(" %d:L%d>%d +%d", after[i].id, before[i].level, after[i].level, after[i].exp - before[i].exp)
    -- the level is the one the ROM's table gives for this much EXP
    local id, lv = after[i].id, after[i].level
    if after[i].exp > before[i].exp and id < 8 and lv < 99 then
      local function need(l) local o = 0x56880 + 0x126 * id + 3 * (l - 2) return rom8(o) + 256 * rom8(o + 1) + 65536 * rom8(o + 2) end
      if after[i].exp < need(lv) or after[i].exp >= need(lv + 1) then fail("level " .. lv .. " does not fit EXP " .. after[i].exp) end
    end
  end
  print(string.format("formation %02X, %dx EXP %dx zenny: shown %s and %s, given %d and %d;%s", f, e, z, tostring(exp), tostring(money), gained, r24(A_ZENNY) - purse, line))
  -- Translations with their own code keep the digits elsewhere: look at the picture there.
  check("shown is given", OWN_CODE or (exp == gained and money == r24(A_ZENNY) - purse))
  return gained, OWN_CODE and r24(A_ZENNY) - purse or money, after
end
-- Strong enough to win anything, whatever the level.
for i = 0, 3 do
  local a = 0x1000 + 0xA0 * i
  if rd8(a) > 0 then mainmemory.write_u16_le(a + 0x62, 999) mainmemory.write_u16_le(a + 0x64, 999) mainmemory.write_u16_le(a + 0x48, 900) mainmemory.write_u16_le(a + 0x4A, 900) end
end
frames(20) savestate.saveslot(9) emu.frameadvance()
for _, f in ipairs(FORMATIONS or { 0x24 }) do
  local e1, z1 = win(f, 1, 1)
  local e8, z8 = win(f, 8, 8)
  local e16, z16 = win(f, 16, 16)
  check("sixteen times", z16 == math.min(z1 * 16, 65535) and e16 > e8)
  local e3, zz = win(f, 3, 1)
  check("8x is eight times", math.abs(e8 - 8 * e1) <= 32 and z8 == math.min(65535, 8 * z1), e8 .. " and " .. z8)
  check("3x EXP leaves zenny alone", math.abs(e3 - 3 * e1) <= 12 and zz == z1)
end
-- Many levels at once, at every text speed: the richest random battles.
for _, f in ipairs(RICH or { 0xE6, 0xE8 }) do
  local e, z, top = win(f, 8, 8, 0)
  for speed = 1, 2 do
    local e2, z2, top2 = win(f, 8, 8, speed)
    check("text speed " .. speed .. " gives the same", e2 == e and z2 == z and top2[0].level == top[0].level)
  end
end
opt("TextSpeed=0") opt("ExpRate=0") opt("ZennyRate=0") opt("RandomBattles=3")
