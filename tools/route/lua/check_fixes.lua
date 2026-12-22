-- Bugs of the original that src/bof2_fixes.c fixes. Start: any state on the field after the first battle.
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
