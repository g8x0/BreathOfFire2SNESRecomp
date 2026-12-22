-- The randomizer (src/bof2_rando.c): chests and dressers give what the running image says, and mark their own flag.
-- From 7_save. BOF2_RANDO="Enabled=on,Seed=BOF2" for a shuffled game; without it the same script proves the original.
-- tools/route/README.md says how to compare the two.
local CHESTS, DRESSERS, ITEMS = 0x63D3A, 0x5B500, 0x70000
local function name(i) local s = "" for k = 0, 7 do local c = rom8(ITEMS + 16 * i + k) if c > 32 and c < 127 then s = s .. string.char(c) end end return s end
local function bag(i) local n = 0 for s = 0, 47 do if rd8(0x5060 + 2 * s) == i then n = n + 1 end end return n end
local function money() return rd8(0x504A) + 256 * rd8(0x504B) + 65536 * rd8(0x504C) end
local function flag(base, n) return rd8(base + (n >> 3)) >> (n & 7) & 1 end
for s = 0, 95 do mainmemory.write_u8(0x5060 + s, 0) end   -- an empty bag
encounters(false)
local function open(what, m, x, y, item, base, n)
  tp(m, x, y + 1, 0)
  local had, purse = bag(item), money()
  press("Up", 4, 4) press("A", 4, 40)
  talk_out()
  local coin = item >= 0x53 and item <= 0x56
  print(string.format("%s: %02X %s, bag %d>%d, zenny %d>%d", what, item, name(item), had, bag(item), purse, money()))
  check(what, flag(base, n) == 1 and (coin and money() > purse or not coin and bag(item) == had + 1))
end
open("chest 54", 0x23, 59, 38, rom8(CHESTS + 54), 0x5630, 54)
open("chest 55", 0x24, 34, 45, rom8(CHESTS + 55), 0x5630, 55)
open("chest 57", 0x28, 20, 30, rom8(CHESTS + 57), 0x5630, 57)
local function dresser(m, n)
  local o = DRESSERS + rom16(DRESSERS + 2 * m)
  for i = 0, rom8(o) - 1 do local r = o + 1 + 4 * i if rom8(r + 3) == n then return rom8(r), rom8(r + 1), rom8(r + 2) end end
end
for _, d in ipairs{ { 0x74, 2 }, { 0x7A, 4 } } do
  local x, y, i = dresser(d[1], d[2])
  open("dresser " .. d[2], d[1], x, y, i, 0x5650, d[2])
end
