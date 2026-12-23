-- Bugs of the original that src/bof2_fixes.c fixes. Start: a late state on the field (the fights need a strong party).
-- About five minutes: luaroute.py --timeout 1200. A script before it can set PART = 1 to 7 for one part of the battles, to run
-- several at once, and HAS = { AgilityUp = true } for the ones a hack fixes itself: "original" then expects the fix.
local HAVE = HAS or {}
local function part(n) return not PART or PART == n end
local function orig(key, name, seen, got) check(name .. (HAVE[key] and " (this hack fixes it)" or ""), seen == not HAVE[key], got) end
local DRAGON_SWORD = 0x7B                              -- worth 0
local WEAPON, LIVE_WEAPON = 0x51F6, 0x1056             -- the first member's weapon: the record and its live copy
set_zenny(50000) tp(0x87)                              -- HomeTown's weapon shop
talk(0, 2)
for _ = 1, 20 do if rd16(0x0D96) == 0x263 then break end press("A", 3, 40) end
wait_until(function() return rd16(0x0D96) == 0x263 and rd8(A_SUB) == 4 end, 600, "shop screen")
frames(120)
mainmemory.write_u8(WEAPON, DRAGON_SWORD) mainmemory.write_u8(LIVE_WEAPON, DRAGON_SWORD)
press("Down", 3, 20) press("Down", 3, 20)              -- Swch
press("A", 3, 90) press("A", 3, 90)                    -- the first item, then the member
press("A", 3, 90) press("A", 3, 90)                    -- offer the weapon, twice
check("priceless trade-in: refused, memory intact", rd8(WEAPON) == DRAGON_SWORD and zenny() == 50000, zenny())
for _ = 1, 12 do if free() then break end press("B", 3, 60) end
check("priceless trade-in: out of the shop", free() and map() == 0x87)

-- ---- battles: each bug with its switch off, then the fix ------------------------------------------------------
-- The other fixes are off by default. game.command("option", "FixName=0/1") switches one for this run only.
savestate.saveslot(15) emu.frameadvance()
local pins = {}                                        -- words held at a value while a battle runs
event.onframestart(function()
  if in_battle() then for a, v in pairs(pins) do mainmemory.write_u16_le(a, v) end end
end, "fix_pins")
-- Scripted battle n ($0CA7) with party that neither dies nor hits hard.
local function boss(n, id)
  pins = {}
  for i = 0, 3 do pins[0x1048 + 0xA0 * i] = 900 pins[0x104A + 0xA0 * i] = 900 pins[0x5202 + 64 * i] = 1 pins[0x1062 + 0xA0 * i] = 1 end
  frames(16)
  mainmemory.write_u8(0x0CA7, n) mainmemory.write_u16_le(0x0CA8, 0x2FE) mainmemory.write_u8(A_REQ, 4)
  wait_until(in_battle, 600, "boss battle") frames(200)
  if rd8(0x140E) ~= id then fail(string.format("boss %02X is %02X", n, rd8(0x140E))) end
end
-- Fight on for up to n rounds; true as soon as seen() is. The first round after a switch was chosen before it.
local function rounds(n, seen)
  local r, count = rd8(0x0F19), 0
  while count <= n do
    press("A", 2, 2)
    if not in_battle() then fail("the battle ended") end
    if rd8(0x0F19) ~= r then
      r = rd8(0x0F19) count = count + 1
      if count > 1 and seen() then return true end
    end
  end
  return false
end
local function done() pins = {} savestate.loadslot(15) frames(30) end   -- back to the field before the battles
local function fix(key, on) game.command("option", "Fix" .. key .. "=" .. on) end
local function chose(spell) return function() return rd8(0x146E) == 4 and rd8(0x146F) == spell end end

-- Shaman luck. LuckCndy makes the game work the stats out again. Equipment may add luck of its own.
if part(1) then
  local old, own = {}, 0
  for i = 0, 1 do old[i] = rd8(0x5060 + i) end
  mainmemory.write_u8(0x5060, 0x0E) mainmemory.write_u8(0x5061, 9)
  for pass = 0, 2 do                                   -- no bonus; bonus, original; bonus, fixed
    mainmemory.write_u16_le(0x5548, pass > 0 and 40 or 0)
    fix("ShamanLuck", pass == 2 and 1 or 0)
    for _ = 1, 5 do if mode() == 6 then break end press("X", 3, 60) end
    frames(60)
    local n = rd8(0x5061)
    for _ = 1, 10 do if rd8(0x5061) ~= n then break end press("A", 3, 60) end
    local more = rd8(0x5209) - rd8(0x520D)
    if pass == 0 then own = more
    elseif pass == 1 then orig("ShamanLuck", "shaman luck, original: bonus of 40 not added", more == own, more)
    else check("shaman luck, fixed: added", more == own + 40, more) end
    for _ = 1, 12 do if free() then break end press("B", 3, 40) end
  end
  fix("ShamanLuck", 0)
  mainmemory.write_u16_le(0x5548, 0) for i = 0, 1 do mainmemory.write_u8(0x5060 + i, old[i]) end
end

-- Guardian (scripted battle $26), and Agility Up in the same fight.
if part(2) then
  boss(0x26, 0xA4)
  local base = rd16(0x5206)
  for on = 0, 1 do
    fix("AgilityUp", on)
    mainmemory.write_u8(0x1077, 8)
    rounds(1, function() return true end)
    local a = rd16(0x1066)
    if on == 0 then orig("AgilityUp", "Agility Up, original: nothing", a == base, a)
    else check("Agility Up, fixed: doubled", a == math.min(2 * base, 511), a) end
  end
  fix("AgilityUp", 0)
  pins[0x1448] = 100 pins[0x144C] = 100
  check("Guardian, original: no cure in 10 rounds at 100 HP", not rounds(10, chose(0x0B)))
  fix("EnemyMagic", 1)
  check("Guardian, fixed: cures himself", rounds(3, chose(0x0B)))
  fix("EnemyMagic", 0) done()
end
if part(3) then
  boss(0x1D, 0x99)
  pins[0x1448] = 7000 pins[0x144A] = 30000 pins[0x144C] = 500
  check("Kuwadora: last phase", rounds(6, function() return rd8(0x1460) == 0x80 end))
  local function casts() return rd8(0x146E) == 4 end
  orig("Kuwadora", "Kuwadora, original: no spell in 12 rounds", not rounds(12, casts))
  fix("Kuwadora", 1)
  check("Kuwadora, fixed: casts", rounds(12, casts))
  fix("Kuwadora", 0) done()
end
if part(4) then
  boss(0x42, 0xBE)
  pins[0x1448] = 2400 pins[0x144C] = 256
  orig("Babaruku", "Babaruku, original: his last spells at full HP", rounds(20, function() return rd8(0x1454) == 0x4F end))
  orig("Babaruku", "Babaruku, original: drains with full AP", rounds(10, chose(6)))
  fix("Babaruku", 1)
  check("Babaruku, fixed: neither", not rounds(12, function() return chose(6)() or rd8(0x1454) == 0x4F end))
  pins[0x144C] = 20
  check("Babaruku, fixed: drains with AP 20", rounds(8, chose(6)))
  -- Shield (spell $16) raises an enemy's magic level, 7 at most; his is 7 already.
  for on = 0, 1 do
    fix("Babaruku", on)
    mainmemory.write_u8(0x1477, 1)
    -- The game works his stats out again when something changes them, so give it time.
    local want = on == 0 and 0 or 7
    check(on == 0 and "Babaruku, original: Shield takes his magic level from 7 to 0" or "Babaruku, fixed: Shield leaves it at 7",
      rounds(20, function() return rd8(0x1468) == want end), rd8(0x1468))
  end
  fix("Babaruku", 0) done()
end
if part(5) then
  boss(0x3F, 0xBC)
  for e = 0, 3 do pins[0x1448 + 128 * e] = 300 end
  pins[0x154C] = 20 pins[0x15CC] = 500                 -- the second Guardeye is short of AP
  mainmemory.write_u8(0x1480, 0)                       -- the first is dead
  mainmemory.write_u8(0x146E, 0) mainmemory.write_u8(0x146F, 0)
  check("old man, original: no help in 8 rounds", not rounds(8, chose(0x4B)))
  fix("EnemyMagic", 1)
  check("old man, fixed: restores its AP", rounds(3, function() return chose(0x4B)() and rd8(0x146D) == 0x0E end))
  fix("EnemyMagic", 0) done()
end
if part(6) then
  boss(0x17, 0x93)                                     -- Witch: should stop casting when short of AP
  pins[0x1448] = 200 pins[0x144C] = 10
  local function casts() return rd8(0x146E) == 4 end
  check("Witch, original: casts with 10 of 128 AP", rounds(60, casts))
  fix("EnemyMagic", 1)
  check("Witch, fixed: does not in 20 rounds", not rounds(20, casts))
  fix("EnemyMagic", 0) done()
end
if part(7) then                                                     -- Road Slug drains: formation $90
  for i = 0, 3 do pins[0x1048 + 0xA0 * i] = 900 pins[0x104A + 0xA0 * i] = 900 end
  pins[0x1448] = 3000 pins[0x144C] = 3
  battle(0x90) frames(200)
  if rd8(0x140E) ~= 0x6D then fail("not a Road Slug") end
  check("Road Slug, original: no drain in 12 rounds with 3 of 33 AP", not rounds(12, chose(6)))
  fix("EnemyMagic", 1)
  check("Road Slug, fixed: drains", rounds(4, chose(6)))
  fix("EnemyMagic", 0) done()
end
