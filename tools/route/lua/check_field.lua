-- Every spell cast from the menu on the map, with the Definitive switches off, on, and on with DreamBR: the same spells
-- work, cost what the table says (half with DreamBR) and leave the game in order. From late45.
local function opt(v) game.command("option", v) end
local function w8(a, v) mainmemory.write_u8(a, v) end
local function w16(a, v) mainmemory.write_u16_le(a, v) end
opt("TextSpeed=2") opt("RandomBattles=0")
local ALL = { "DeEnemies", "DeItems", "DeSpells", "DeLearn", "DeStart", "DeLevels", "DeDrops", "DeShops", "DeWisdom", "DeStatus",
              "DeElements", "DeGear", "DeSkills", "DeFusion", "DeSmoke", "DeWarp", "DeBoombada", "DeNames", "DeEnding", "UncapDamage", "UncapStats" }
local REC = 0x51E0
savestate.saveslot(4) frames(3)
local function cost(s) return rom16(0x584F0 + 16 * s + 8) end
local r = {}
for pass = 0, 2 do
  savestate.loadslot(4) frames(3)
  for _, o in ipairs(ALL) do opt(o .. "=" .. (pass > 0 and 1 or 0)) end
  frames(90)                                             -- the original waits a moment before it takes X again
  if pass == 2 then w16(REC + 0x1E, 0x50) end
  savestate.saveslot(5) frames(3)
  r[pass] = {}
  for s = 1, 0x36 do
    savestate.loadslot(5) frames(3)
    for i = 0, 8 do for k = 0, 31 do w8(0x5420 + 32 * i + k, 0) end w8(0x5420 + 32 * i, s) end
    w16(REC + 0x0C, 90) w16(REC + 0x0E, 90) w16(REC + 8, 20) local bag = 0 for k = 0, 95 do bag = bag + rd8(0x5060 + k) end
    local hp, m = rd16(REC + 8), map()
    frames(20) press("X", 3, 20) wait_until(function() return mode() == 6 end, 200, "menu") frames(170) for _, d in ipairs{ "Down", "A", "A", "A", "A" } do press(d, 3, 45) end
    if PICS and pass < 2 then game.command("shot", PICS .. string.format("field%d_%02X.bmp", pass, s)) frames(1) end
    frames(100) for k = 0, 95 do bag = bag - rd8(0x5060 + k) end check("no item used", bag == 0)
    local spent, healed = 90 - rd16(REC + 0x0C), rd16(REC + 8) - hp
    for _ = 1, 14 do if free() then break end press("B", 3, 40) end
    if not free() then wait_until(free, 900, string.format("spell %02X", s)) end
    r[pass][s] = { spent, healed, map() ~= m or map() == 0, cost(s) }
  end
end
local wrong, cast = 0, 0
for s = 1, 0x36 do
  local a, b, c = r[0][s], r[1][s], r[2][s]
  if a[1] > 0 or b[1] > 0 or c[1] > 0 then cast = cast + 1
    print(string.format("%02X | AP %d healed %d moved %s | AP %d healed %d moved %s | AP %d healed %d moved %s", s, a[1], a[2], tostring(a[3]), b[1], b[2], tostring(b[3]), c[1], c[2], tostring(c[3])))
    if a[1] ~= a[4] or b[1] ~= b[4] or c[1] ~= c[4] - c[4] // 2 then wrong = wrong + 1 print("  WRONG, the table says " .. a[4] .. ", " .. b[4]) end
  end
end
check("spells work on the map", cast >= 6, cast) check("they cost what they should", wrong == 0, wrong)
for _, o in ipairs(ALL) do opt(o .. "=0") end
