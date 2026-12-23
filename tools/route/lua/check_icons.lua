-- The signs in front of the Definitive names (src/bof2_icons.c). From 7_save. PICS = "folder/" keeps pictures.
local function opt(s) game.command("option", s) frames(3) end
local function shot(n) if PICS then game.command("shot", PICS .. n .. ".bmp") frames(1) end end
local TALL = { 0x0F, 0x11, 0x20, 0x21, 0x2E, 0x40, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xF5, 0xF6 }
local SMALL = { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0xFB, 0xFC, 0xFD }
local function tiles(list)                              -- the signs' places in the letters the picture chip holds now
  local t = {}
  for _, n in ipairs(list) do t[#t + 1] = game.command("vram", string.format("%X", 0x8000 + 16 * n)) end
  return table.concat(t)
end
local function used(list)                               -- how many different ones the window map shows
  local seen, n = {}, 0
  for a = 0x2000, 0x27FE, 2 do seen[rd16(a) & 0x3FF] = true end
  for _, t in ipairs(list) do if seen[t] then n = n + 1 end end
  return n
end
local function bag(list) for a = 0x5060, 0x50BF do mainmemory.write_u8(a, 0) end
  for i, k in ipairs(list) do mainmemory.write_u8(0x505E + 2 * i, k) mainmemory.write_u8(0x505F + 2 * i, 1) end end
local function close() for _ = 1, 8 do if free() then break end press("B", 3, 60) end frames(30) end
local function open_bag() press("X", 3, 150) press("A", 3, 90) press("A", 3, 90) end
local ONE_OF_EACH = { 0x66, 0x5C, 0x5D, 0x8E, 0x87, 0x71, 0x9D, 0xDD, 0xB4, 0xC6, 0xE7, 0xF9 }

encounters(false) opt("DeNames=0") frames(5)
local plain = tiles(TALL)
bag(ONE_OF_EACH) open_bag()
check("off: no window shows these letters", used(TALL) == 0, used(TALL))
close() savestate.saveslot(7) frames(3)
opt("DeNames=1") frames(3)
local drawn = tiles(TALL)
check("switched on during play: the signs are there", drawn ~= plain)
open_bag() shot("bag")
check("all twelve signs in the bag", used(TALL) == 22, used(TALL))
close() savestate.saveslot(8) frames(3)
opt("DeNames=0")
check("off again: the letters are the original's", tiles(TALL) == plain)
savestate.loadslot(8) frames(4)
check("a state from the other side, off", tiles(TALL) == plain)
opt("DeNames=1") savestate.loadslot(7) frames(4)
check("a state from the other side, on", tiles(TALL) == drawn)
press("X", 3, 150) press("Down", 3, 60) press("Down", 3, 60) press("A", 3, 90) press("A", 3, 90) shot("equip")
check("signs in the equipment", used(TALL) >= 2, used(TALL)) close()

battle(0x01)
for _ = 1, 180 do if rd8(0xF00) == 2 and rd8(0xF01) == 6 then break end frames(5) end frames(20)
local small = tiles(SMALL)
for _ = 1, 3 do press("Down", 3, 40) end press("A", 3, 90) shot("battle")
check("signs in the small letters of a battle", used(SMALL) >= 6, used(SMALL))
opt("DeNames=0") local blank = tiles(SMALL)
check("off in a battle: blank again", blank == string.rep("F", #blank))
opt("DeNames=1") check("and on", tiles(SMALL) == small and small ~= blank)
for _ = 1, 4 do press("B", 3, 40) end fight() talk_out()

-- HomeTown's weapon shop
set_zenny(50000) tp(0x87) talk(0, 2)
for _ = 1, 20 do if rd16(0x0D96) == 0x263 then break end press("A", 3, 40) end frames(120)
press("A", 3, 90) shot("shop")
check("signs in the weapon shop", used(TALL) >= 2, used(TALL))
for _ = 1, 10 do if free() then break end press("B", 3, 60) end

-- A message, and the voice's text (tools/route/README.md): BOF2_RANDO="Enabled=on,Seed=A" puts a staff in this chest.
tp(0x24, 34, 46, 0) press("Up", 4, 4) press("A", 4, 120) shot("chest")
check("a staff in the chest", rom8(0x63D3A + 55) == 0x8A)
check("the sign in the message", used(TALL) >= 1, used(TALL))
talk_out()
