-- HomeTown's item shop: buy one Worm (4 zenny). $1CB9 is the list row, $1CC3 the item, $1CC4 the amount.
local WORM = 0x1F
leave() leave()
check("HomeTown", map() == 0x02)
go(0x88)
talk(0, 2)
for _ = 1, 20 do if rd16(0x0D96) == 0x263 then break end press("A", 3, 40) end
wait_until(function() return rd16(0x0D96) == 0x263 and rd8(A_SUB) == 4 end, 600, "shop screen")
frames(90)
press("A", 3, 60)                                      -- Buy
for _ = 1, 10 do if rd8(0x1CC3) == WORM then break end press("Down", 3, 20) end
check("Worm under the cursor", rd8(0x1CC3) == WORM and rd8(0x1CC4) == 1)
local z = zenny()
press("A", 3, 60)
check("paid 4 zenny", zenny() == z - 4, z .. " > " .. zenny())
check("Worm in the bag", rd8(0x5060) == WORM and rd8(0x5061) == 1)
for _ = 1, 10 do if free() then break end press("B", 3, 60) end
check("out of the shop", free() and map() == 0x88)
