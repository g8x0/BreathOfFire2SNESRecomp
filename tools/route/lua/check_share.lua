-- Shared experience (src/bof2_share.c): the same battle with every choice. Start from late45.
local function opt(v) game.command("option", v) end
opt("TextSpeed=2") opt("RandomBattles=0") opt("SharedExp=0")
local function r24(a) return rd16(a) + 65536 * rd8(a + 2) end
local REC = 0x51E0
local function members()
  save_party()
  local t = {}
  for i = 0, 8 do
    local a = REC + 64 * i
    t[i] = { id = rd8(a + 6), level = rd8(a + 7), exp = r24(a + 0x2E), hp = rd16(a + 8), max = rd16(a + 0x0A), atk = rd16(a + 0x22),
             str = rd8(a + 0x11), learned = rd8(0x51D0 + rd8(a + 6)), flags = rd8(a + 4), state = rd8(a + 5), all = "" }
    for j = 0, 63 do t[i].all = t[i].all .. string.format("%02X", rd8(a + j)) end
  end
  return t
end
local function shown(a)
  local s = ""
  for i = 1, 8 do local c = rd8(a + i) if c < 0x30 or c > 0x39 then break end s = s .. string.char(c) end
  return tonumber(s)
end
local function need(id, l) local o = 0x56880 + 0x126 * (id == 8 and 4 or id) + 3 * (l - 2) return rom8(o) + 256 * rom8(o + 1) + 65536 * rom8(o + 2) end
local function win(f, share, rate, setup)
  savestate.loadslot(9) emu.frameadvance()
  opt("SharedExp=" .. share) opt("ExpRate=" .. rate)
  if setup then setup() end
  local before = members()
  battle(f)
  local exp
  local f0 = emu.framecount()
  while in_battle() do
    if emu.framecount() - f0 > 20000 then fail("battle did not end") end
    press("A", 3, 12)
    if rd8(0x1C80) ~= 0 and rd8(0x0F80) + rd8(0x0F81) > 0 and shown(0x6500) then exp = shown(0x6500) end
  end
  wait_until(free, 900, "field after battle")
  local after, line = members(), ""
  for i = 0, 8 do
    local a, b = after[i], before[i]
    a.gain = a.exp - b.exp
    line = line .. string.format(" %d:L%d>%d +%d", a.id, b.level, a.level, a.gain)
    if a.gain > 0 and a.level < 99 and (a.exp < need(a.id, a.level) or a.exp >= need(a.id, a.level + 1)) then fail("member " .. a.id .. " level " .. a.level .. " does not fit EXP " .. a.exp) end
  end
  print(string.format("share %d rate %d formation %02X shown %s:%s", share, rate, f, tostring(exp), line))
  return after, before, exp
end
for i = 0, 3 do
  local a = 0x1000 + 0xA0 * i
  mainmemory.write_u16_le(a + 0x62, 999) mainmemory.write_u16_le(a + 0x64, 999) mainmemory.write_u16_le(a + 0x48, 900) mainmemory.write_u16_le(a + 0x4A, 900)
end
frames(20) savestate.saveslot(9) emu.frameadvance()
local F = FORMATION or 0xE6
local off, was, e0 = win(F, 0, 0)
for i = 4, 8 do check("off: member " .. off[i].id .. " unchanged", off[i].all == was[i].all) end
local full, _, e1 = win(F, 2, 0)
check("the number on the screen is the fighters' own", e1 == e0)
for i = 0, 3 do check("fighter " .. full[i].id .. " as without sharing", full[i].all == off[i].all) end
for i = 4, 8 do check("full: member " .. full[i].id .. " learns", full[i].gain > 0) end
local half = win(F, 1, 0)
for i = 4, 8 do check("half: member " .. half[i].id, math.abs(half[i].gain * 2 - full[i].gain) <= 3, half[i].gain .. " and " .. full[i].gain) end
local big, small = win(F, 2, 7)
for i = 4, 8 do check("many levels: member " .. big[i].id .. " grows", big[i].level > small[i].level and big[i].max > small[i].max and big[i].hp - small[i].hp == big[i].max - small[i].max and big[i].str > small[i].str and big[i].learned >= small[i].learned) end
-- Not joined, and knocked out
local out, had = win(F, 3, 0, function() mainmemory.write_u8(REC + 64 * 5 + 4, 0x80) mainmemory.write_u8(REC + 64 * 6 + 5, 0x80) end)
check("not joined: nothing", out[5].all == had[5].all) check("knocked out: nothing", out[6].all == had[6].all)
local top = 0 for i = 0, 8 do if i ~= 5 then top = math.max(top, had[i].exp) end end
for i = 0, 8 do if i ~= 5 and i ~= 6 then check("equal: member " .. out[i].id .. " lifted", out[i].exp > top, out[i].exp .. " over " .. top) end end
opt("SharedExp=0") opt("ExpRate=0")
