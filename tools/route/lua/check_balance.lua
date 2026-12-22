-- The numbers of the Definitive Edition (src/bof2_balance.c), each switch alone: in the image while on, the original's
-- after. From late45.
local function opt(v) game.command("option", v) end
opt("TextSpeed=2") opt("RandomBattles=0")
local function hex(a, n)                                -- a frame now and then: a script may only do so much in one
  local t = {} for i = 0, n - 1 do t[#t + 1] = string.format("%02X", rom8(a + i)) if i % 500 == 499 then emu.frameadvance() end end
  return table.concat(t)
end
-- key, place, bytes, the original's, the Definitive's
local T = {
  { "DeEnemies", 0x59000 + 32 * 0, 0 }, { "DeItems", 0x70000 + 16 * 0xB0, 8 }, { "DeSpells", 0x584F8 + 16 * 0x36, 2 },
  { "DeLearn", 0x5AA00, 0xE0 }, { "DeStart", 0x87C, 0x300 }, { "DeLevels", 0x56880, 0x200 }, { "DeDrops", 0x54B40, 0x80 },
  { "DeShops", 0x3FB7A, 1 }, { "DeStatus", 0x18E5F, 6 }, { "DeElements", 0x18FBF, 6 }, { "DeSkills", 0x1902E, 8 }, { "DeNames", 0x70020, 8 },
}
T[1][2], T[1][3] = 0x59000, 32 * 0x60
local ALSO = { DeLevels = "DeEnemies DeStart DeLevels", DeDrops = "DeEnemies DeDrops", DeNames = "DeEnemies DeNames" }   -- they own parts of those tables
local was = {}
for i, t in ipairs(T) do was[i] = hex(t[2], t[3]) end
for i, t in ipairs(T) do
  opt(t[1] .. "=1") frames(3)
  local n = {} for j, u in ipairs(T) do if hex(u[2], u[3]) ~= was[j] then n[#n + 1] = u[1] end end
  check(t[1] .. " alone", table.concat(n, " ") == (ALSO[t[1]] or t[1]), table.concat(n, " "))
  opt(t[1] .. "=0") frames(3)
  check(t[1] .. " off again", hex(t[2], t[3]) == was[i])
end
-- Experience moves between the curves with level and progress kept, through save states too.
local REC = 0x51E0
local function exp(i) local a = REC + 64 * i + 0x2E return rd8(a) + 256 * rd8(a + 1) + 65536 * rd8(a + 2) end
local function lev() local t = "" for i = 0, 8 do t = t .. rd8(REC + 64 * i + 7) .. " " end return t end
local function all() local t = {} for i = 0, 8 do t[i] = exp(i) end return t end
local function need(i) local id, l = rd8(REC + 64 * i + 6), rd8(REC + 64 * i + 7) if id == 8 then id = 4 end
  local a = 0x56880 + 0x126 * id + 3 * (l - 1) local function r(x) return rom8(x) + 256 * rom8(x + 1) + 65536 * rom8(x + 2) end
  return l > 1 and r(a - 3) or 0, r(a) end
local e0, l0 = all(), lev()
savestate.saveslot(7) frames(3)
opt("DeLevels=1") frames(4)
local e1 = all() print("experience " .. e0[0] .. " becomes " .. e1[0])
for i = 0, 8 do local lo, hi = need(i) check("record " .. i .. " is inside its level", e1[i] >= lo and e1[i] < hi, lo .. " " .. e1[i] .. " " .. hi) end
savestate.saveslot(8) frames(3)
opt("DeLevels=0") frames(4)
local e2 = all() for i = 0, 8 do check("back, record " .. i, math.abs(e2[i] - e0[i]) <= 2 and lev() == l0, e2[i] .. " " .. e0[i]) end
savestate.loadslot(8) frames(4) local e3 = all() for i = 0, 8 do check("state from the other side, record " .. i, math.abs(e3[i] - e0[i]) <= 2) end
opt("DeLevels=1") frames(4) savestate.loadslot(7) frames(4) local e4 = all() for i = 0, 8 do check("and the other way, record " .. i, e4[i] == e1[i]) end
-- A battle with levels, then gear: the port's sums are the game's
for _, t in ipairs(T) do opt(t[1] .. "=1") end opt("SharedExp=2") opt("ExpRate=8") frames(4)
battle(0xE6)
local f0 = emu.framecount()
while in_battle() do
  if emu.framecount() - f0 > 9000 then fail("battle did not end") end
  for i = 0, 3 do local b = 0x1000 + 0xA0 * i mainmemory.write_u16_le(b + 0x48, 900) mainmemory.write_u16_le(b + 0x62, 900) end
  press("A", 3, 5)
end
wait_until(free, 900, "field")
print("levels " .. l0 .. "now " .. lev()) check("levels gained", lev() ~= l0)
local function shown(i) local a = REC + 64 * i return string.format("%d %d %d %d %d", rd16(a + 0x22), rd16(a + 0x24), rd16(a + 0x26), rd8(a + 0x28), rd8(a + 0x29)) end
for i = 0, 8 do check("stats of record " .. i, shown(i) == game.command("stats", tostring(i)), shown(i) .. " and " .. game.command("stats", tostring(i))) end
for _, t in ipairs(T) do opt(t[1] .. "=0") end opt("SharedExp=0") opt("ExpRate=0") frames(4)
for i, t in ipairs(T) do check(t[1] .. " off after play", hex(t[2], t[3]) == was[i]) end
