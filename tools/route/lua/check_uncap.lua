-- Uncapped damage and stats (src/bof2_uncap.c, src/bof2_stats.c). Start from late45.
local function opt(v) game.command("option", v) end
opt("RandomBattles=0") opt("TextSpeed=2")
local REC = 0x51E0
local function w16(a, v) mainmemory.write_u16_le(a, v) end
local function shown(i) local a = REC + 64 * i return string.format("%d %d %d %d %d", rd16(a + 0x22), rd16(a + 0x24), rd16(a + 0x26), rd8(a + 0x28), rd8(a + 0x29)) end
local function rules(n, what) for _ = 1, 200 do if rd8(0x51DA) == n then return end emu.frameadvance() end fail("rules " .. what) end
-- The port's sums are the game's own
for i = 0, 8 do check("stats of record " .. i, shown(i) == game.command("stats", tostring(i)), shown(i) .. " and " .. game.command("stats", tostring(i))) end
check("a save from the original is not touched", rd8(0x51DA) == 0)
-- ---- Stats
local was = {} for i = 0, 8 do was[i] = shown(i) end
w16(REC + 0x13, 700) mainmemory.write_u8(REC + 0x11, 255) w16(0x5540, 400) w16(0x5542, 600) w16(REC + 0x0E, 800)
savestate.saveslot(8)
opt("UncapStats=1") rules(1, "on")
local a, d, g = rd16(REC + 0x22), rd16(REC + 0x24), rd16(REC + 0x26)
print("stats " .. shown(0)) check("above 511", a > 511 and d > 511 and g > 511 and a <= 999 and d <= 999 and g <= 999)
-- The game's own sums, by taking off and putting on: the menu's Equip page works them out again
savestate.saveslot(7)
opt("UncapStats=0") rules(0, "off") print("off " .. shown(0))
check("off: 511 at most", rd16(REC + 0x22) <= 511 and rd16(REC + 0x24) <= 511 and rd16(REC + 0x26) <= 511 and rd16(REC + 0x0E) == 511)
for i = 1, 7 do check("off: record " .. i, shown(i) == was[i]) end
savestate.loadslot(7) emu.frameadvance() rules(0, "a save state from the other rules") check("worked out again after loading", rd16(REC + 0x22) <= 511)
opt("UncapStats=1") savestate.loadslot(8) emu.frameadvance() rules(1, "and the other way") check("again", rd16(REC + 0x22) == a)
-- ---- A level with it on: the game's own sums ($C3:B3BA), with the hooks in, are the port's
opt("SharedExp=2") opt("ExpRate=8")
for i = 0, 3 do local b = 0x1000 + 0xA0 * i w16(b + 0x48, 900) end
battle(0xE6)
local e = 0
local function boost() for i = 0, 3 do local b = 0x1000 + 0xA0 * i w16(b + 0x62, 6000) end end
local seen, most, shots = 0, 0, 0
local function fight_on(what)
  local f0 = emu.framecount()
  while in_battle() do
    if emu.framecount() - f0 > 12000 then fail("battle did not end") end
    boost() press("A", 3, 5)
    for k = 0, 5 do local b = 0x1400 + 0x80 * k if rd8(b) ~= 0 and rd16(b + 0x72) < 0x8000 then most = math.max(most, rd16(b + 0x72)) end end
  end
  wait_until(free, 900, "field after " .. what)
end
print("in battle attack " .. rd16(0x1062) .. " defence " .. rd16(0x1064))
check("the fight has them", rd16(0x1062) == a or rd16(0x1062) == 6000)
fight_on("a battle") check("damage as in the original", most <= 1998, most)   -- 999, twice for a second hit
for i = 0, 8 do check("after a level: record " .. i, shown(i) == game.command("stats", tostring(i)), shown(i) .. " and " .. game.command("stats", tostring(i))) end
-- ---- Damage
opt("UncapDamage=1") opt("UncapStats=0") most = 0
savestate.loadslot(8) emu.frameadvance()
battle(0xE6) for k = 0, 5 do local b = 0x1400 + 0x80 * k if rd8(b) ~= 0 then w16(b + 0x48, 20000) w16(b + 0x4A, 20000) end end
local hp = {} for k = 0, 5 do hp[k] = rd16(0x1448 + 0x80 * k) end
local f0, drop, shot = emu.framecount(), 0, 0
while emu.framecount() - f0 < 2500 do
  boost() press("A", 3, 1)
  for k = 0, 5 do
    local h = rd16(0x1448 + 0x80 * k)
    if h < hp[k] then drop = math.max(drop, hp[k] - h) end hp[k] = h
  end
  if PICS and rd8(0x0F3D) > 0 and rd16(0x1472) > 999 and rd16(0x1472) < 0x8000 and shot < 40 then shot = shot + 1 game.command("shot", PICS .. string.format("n%02d.bmp", shot)) end
end
print("most taken in one hit " .. drop) check("above 999, 9999 a hit at most", drop > 999 and drop <= 2 * 9999)
opt("UncapDamage=0") opt("SharedExp=0") opt("ExpRate=0")
