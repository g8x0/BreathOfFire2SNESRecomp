-- Casts every battle spell and Ryu's dragon spells once, for the picture options. Start from 7_save.
-- The picture is judged from logs, once with the option off and once on (see tools/route/README.md):
--   BOF2_FLASH_LOG=<file>  then tools/route/flash_meter.py <file>
--   BOF2_WAVE_LOG=1        prints a [wave] line for every layer held still (WaveEffects=0)
-- FIRST, LAST: spell ids, 1 to 0x2C by default. 0x1D to 0x20 are not battle spells. DRAGONS = false skips those.
local function st() return rd8(0x0F00) * 65536 + rd8(0x0F01) * 256 + rd8(0x0F02) end
local MENU = 0x020602
local ORDER = { "Ryu", "Rand", "Spar", "Nina" }
local ID = { 0, 2, 7, 4 }
local function top()                                      -- nobody dies, and the enemies hardly hit
  for i = 0, 3 do local a = 0x1000 + 0xA0 * i
    if rd8(a) > 0 then for _, o in ipairs{ 0x48, 0x4A, 0x4C, 0x4E } do mainmemory.write_u16_le(a + o, 900) end end end
  for i = 0, 4 do local a = 0x1400 + 0x80 * i
    if rd8(a) > 0 then mainmemory.write_u16_le(a + 0x48, 9999) mainmemory.write_u16_le(a + 0x4A, 9999) mainmemory.write_u16_le(a + 0x62, 1) end end
end
local function menu(what)
  wait_until(function() top() return st() == MENU or not in_battle() end, 6000, "battle menu") frames(6)
  if not in_battle() then fail("battle over at " .. what) end
end
local function choose(m, s)                               -- the only spell in the list, for the member whose turn it is
  local list = 0x5420 + 32 * ID[m]
  for i = 0, 31 do mainmemory.write_u8(list + i, 0) end
  mainmemory.write_u8(list, s)
  press("Down", 3, 8) press("Down", 3, 8) press("A", 3, 20)
  for _ = 1, 3 do press("A", 3, 14) if st() == MENU or rd8(0x0F00) ~= 2 then return true end end
  for _ = 1, 5 do if st() == MENU then break end press("B", 3, 14) end
  return false
end
local function attack() press("Up", 3, 8) press("Up", 3, 8) press("A", 3, 14) press("A", 3, 14) end

for _, who in ipairs(ORDER) do set_level(who, 40) emu.frameadvance() end
party(table.unpack(ORDER))
encounters(false)
battle(0xE8) frames(200)
local cast, s = 0, FIRST or 1
while s <= (LAST or 0x2C) do
  for m = 1, 4 do
    menu(string.format("spell %02X", s))
    if choose(m, s) or choose(m, s) then cast = cast + 1 else print(string.format("spell %02X not cast", s)) attack() end
    s = s + 1
  end
end
menu("the end")
print("spells cast " .. cast)
check("spells cast", cast >= math.min(40, (LAST or 0x2C) - (FIRST or 1) + 1))
if DRAGONS ~= false then
  savestate.saveslot(8) emu.frameadvance()
  for d = 0x33, 0x38 do
    savestate.loadslot(8) emu.frameadvance() top()
    check(string.format("dragon %02X chosen", d), choose(1, d) or choose(1, d))
    for _ = 1, 3 do press("A", 3, 14) press("A", 3, 14) end
    frames(1500)
  end
end
