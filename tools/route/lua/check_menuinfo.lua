-- Shop notes, clearer descriptions and the sorted bag. Start it from a late save (all nine members, some of them
-- united) on a map where the party can walk.
local function opt(s) game.command("option", s) frames(3) end
local function numbers(s) local t = {} for v in s:gmatch("%-?%d+") do t[#t + 1] = tonumber(v) end return t end
local function game_stats(a) return { rd16(a + 0x22), rd16(a + 0x24), rd16(a + 0x26), rd8(a + 0x28), rd8(a + 0x29) } end
local function same(a, b, at) for i = 1, 5 do if a[i] ~= b[(at or 0) + i] then return false end end return true end
local function bag(list)
  for a = 0x5060, 0x50BF do mainmemory.write_u8(a, 0) end
  for i, p in ipairs(list) do mainmemory.write_u8(0x505E + 2 * i, p[1]) mainmemory.write_u8(0x505F + 2 * i, p[2]) end
end
local function bagtext()
  local t = {}
  for a = 0x5060, 0x50BE, 2 do if rd8(a) + rd8(a + 1) > 0 then t[#t + 1] = string.format("%02X:%02X", rd8(a), rd8(a + 1)) end end
  return table.concat(t, " ")
end
local function leave() for _ = 1, 8 do if free() then break end press("B", 3, 60) end frames(30) end
encounters(false)

frames(10)                                              -- the stats follow the rules in effect once the game runs
-- 1. The copy of the stat math against the numbers the game keeps.
local wrong, united = {}, 0
for i = 0, 8 do
  local a = 0x51E0 + 64 * i
  local id = rd8(a + 6)
  if rd16(0x5540 + 16 * id) + rd16(0x5542 + 16 * id) > 0 then united = united + 1 end
  if not same(game_stats(a), numbers(game.command("shopstats", i .. " 0"))) then wrong[#wrong + 1] = i end
end
check("stats of all nine members", #wrong == 0, table.concat(wrong, ","))
check("some of them are united", united >= 1, united)

-- 2. A sword and an armour, put on in the game's own menu.
bag{ { 0x7D, 0x11 }, { 0xCC, 0x21 } }
local sword = numbers(game.command("shopstats", "0 7D"))
press("X", 3, 150) press("Down", 3, 60) press("Down", 3, 60) press("A", 3, 90) press("A", 3, 90)
press("A", 3, 90) press("A", 3, 90)
check("sword put on", rd8(0x51E0 + 0x16) == 0x7D and same(game_stats(0x51E0), sword, 6), table.concat(sword, " "))
local armour = numbers(game.command("shopstats", "0 CC"))
press("Down", 3, 60) press("A", 3, 90) press("A", 3, 90)
check("armour put on", rd8(0x51E0 + 0x1A) == 0xCC and same(game_stats(0x51E0), armour, 6), table.concat(armour, " "))
leave()

-- 3. The bag: the option leaves exactly what the game's Clean leaves.
local mixed = { { 0x7D, 0x11 }, { 0x02, 3 }, { 0x01, 5 }, { 0, 0 }, { 0x02, 8 }, { 0x50, 1 }, { 0xCC, 0x21 }, { 0x01, 7 },
  { 0x1F, 2 }, { 0x3F, 1 }, { 0x1F, 2 }, { 0x7D, 0x11 }, { 0x3F, 1 }, { 0x19, 1 } }
opt("SortBag=0") bag(mixed)
local before = bagtext()
press("X", 3, 150)
check("off leaves the bag alone", bagtext() == before)
press("A", 3, 90) press("Down", 3, 60) press("Down", 3, 60) press("Down", 3, 60) press("A", 3, 90) press("A", 3, 90)
local clean = bagtext()
check("the game's Clean", clean ~= before, clean)
leave()
opt("SortBag=1") bag(mixed)
press("X", 3, 150)
check("on does the same", bagtext() == clean, bagtext())
leave() opt("SortBag=0")

-- 4. Descriptions: the texts themselves, read the way the game does.
local function text(record)
  local id = rom16(record + 10) & 0xFFF
  local bank = 0x290000
  for i = 0, 2 do if id >= rom16(0x22DDF2 + 2 * i) then bank = bank + 0x10000 end end
  local a, s = bank + rom16(0x22E000 + 2 * id), ""
  while true do
    local c = rom8(a) a = a + 1
    if c == 1 or #s > 80 then return s end
    if c == 3 then
      local d = 0x22D000 + rom16(0x22DE00 + 2 * rom8(a)) a = a + 1
      for k = 1, rom8(d) do s = s .. string.char(rom8(d + k)) end
    else s = s .. string.char(c) end
  end
end
local function all()
  local t = {}
  for i = 1, 255 + 83 do
    t[#t + 1] = text(i < 256 and 0x70000 + 16 * i or 0x584F0 + 16 * (i - 255)):gsub("\xFF", " ")
    if i % 8 == 0 then emu.frameadvance() end           -- a call may only run so many instructions
  end
  return t
end
local function moved()                                  -- the 16 messages that change banks
  local t = {}
  for id = 0xD60, 0xD6F do
    local a = (id >= rom16(0x22DDF6) and 0x2C0000 or 0x2B0000) + rom16(0x22E000 + 2 * id)
    for k = 0, 20 do t[#t + 1] = rom8(a + k) end
  end
  return table.concat(t, ",")
end
opt("ClearNotes=0")
local plain, story = all(), moved()
opt("ClearNotes=1")
local new, changed, long = all(), 0, 0
for i = 1, #new do if new[i] ~= plain[i] then changed = changed + 1 if #new[i] > 28 then long = long + 1 end end end
check("descriptions change", changed == 47 + game.command("option", "DeGear"), changed)   -- and DreamBR's, when it halves AP
check("none reaches the border of the box (28 letters fit)", long == 0, long)
check("the moved messages are the same", moved() == story)
-- ("-" and ";" are the full stop and the comma of the game's letters)
check("a fire spell", new[255 + 0x0A] == "Fire power 25; one foe", new[255 + 0x0A])
check("the longest breath", new[255 + 0x36] == "Supreme breath; all foes", new[255 + 0x36])
check("an accessory", new[0x3F] == "Off- up 10", new[0x3F])
opt("ClearNotes=0")
local again = all()
local ok = true for i = 1, #again do ok = ok and again[i] == plain[i] end
check("off brings the old ones back", ok)

-- 5. A save made with the switches one way, loaded with them the other way.
local four = { "ClearNotes", "SortBag", "ShopCompare", "ShopOwned" }
local function all_to(v) for _, o in ipairs(four) do opt(o .. "=" .. v) end end
for _, first in ipairs{ 1, 0 } do
  all_to(first) bag(mixed)
  savestate.saveslot(9) emu.frameadvance()
  all_to(1 - first)
  savestate.loadslot(9) frames(5)
  local line = text(0x70000 + 16 * 0x3F):gsub("\xFF", " ")
  check("saved " .. first .. ", loaded " .. 1 - first .. ": texts follow the switch",
    (line == "Off- up 10") == (first == 0), line)
  check("the bag is as it was saved", bagtext() == before)
  press("X", 3, 150)
  check("and is sorted only when the switch is on", bagtext() == (first == 0 and clean or before), bagtext())
  leave()
end
all_to(0)
