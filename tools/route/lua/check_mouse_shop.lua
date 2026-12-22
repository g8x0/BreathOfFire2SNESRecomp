-- Mouse in a shop and in a yes-or-no question (src/bof2_mouse.c). From state 4b, HomeTown.
local function mouse(v) return game.command("mouse", v) end
local function lit() return mouse("") end
local function move(x, y) mouse(string.format("move %d %d", x * 8 + 4, y * 8 + 6)) frames(100) end
local function click(x, y) mouse(string.format("move %d %d", x * 8 + 4, y * 8 + 6)) mouse("click") frames(120) end
game.command("option", "Mouse=1")
leave() leave() go(0x88)
mainmemory.write_u16_le(A_ZENNY, 9000) mainmemory.write_u8(0x5060, 2) mainmemory.write_u8(0x5061, 3)
talk(0, 2) mouse("move 100 60")
for _ = 1, 20 do if rd16(0x0D96) == 0x263 then break end mouse("click") frames(40) end
wait_until(function() return rd16(0x0D96) == 0x263 and rd8(A_SUB) == 4 end, 600, "a click talks on to the shop")
frames(120)
click(4, 15)                                           -- Buy
check("the list", lit() == "14 7 8 2" and rd8(0x1CC4) == 1, lit())
move(28, 12)                                           -- the price of LifePl
check("a price picks its line", lit() == "14 11 8 2" and rd8(0x1CC4) == 1, lit() .. " x" .. rd8(0x1CC4))
move(28, 8) mouse("wheel -2") frames(100)
check("wheel over the price: three", rd8(0x1CC4) == 3, rd8(0x1CC4))
mouse("wheel 1") frames(60)
check("and back to two", rd8(0x1CC4) == 2, rd8(0x1CC4))
click(15, 7)
check("two bought for 16", zenny() == 9000 - 16, zenny())
move(15, 16) mouse("wheel 1") frames(60)
check("wheel over the names: next line", lit() == "14 17 8 2", lit())
mouse("back") frames(90)
click(4, 17)                                           -- Sell
check("the bag to sell from", lit() == "7 12 8 2", lit())
click(8, 12)
check("how many: the list stays lit", lit() == "7 12 8 2" and rd8(0x1CC4) == 3, lit() .. " x" .. rd8(0x1CC4))
move(17, 13)
check("the list behind is not asked", lit() == "7 12 8 2" and rd8(0x1CC4) == 3, lit() .. " x" .. rd8(0x1CC4))
mouse("wheel 1") frames(60)
check("wheel down: two", rd8(0x1CC4) == 2, rd8(0x1CC4))
mouse("wheel -1") frames(60)
check("wheel up: three", rd8(0x1CC4) == 3, rd8(0x1CC4))
click(12, 21)
check("really sell it: No is lit", lit() == "27 2 3 2", lit())
move(24, 2)
check("Yes", lit() == "23 2 3 2", lit())
local z = zenny()
click(24, 2)
check("sold", zenny() > z, zenny())
for _ = 1, 10 do if free() then break end mouse("back") frames(90) end
check("right click leaves the shop", free() and map() == 0x88)
