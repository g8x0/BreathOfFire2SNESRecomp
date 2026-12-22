-- After a restart: load slot 1 and find the same game.
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
for _ = 1, 40 do if rd8(0x1D69) ~= 0 then break end press("Start", 4, 60) end
check("file menu", rd8(0x1D69) ~= 0)
for _ = 1, 30 do if map() ~= 0x26C then break end press("A", 4, 60) end
wait_until(free, 900, "loaded game")
check("back in HomeTown", map() == 0x02)
check("same hero", rd8(0x51E0) == 0x52 and rd8(0x51E1) == 0x79 and rd8(0x51E2) == 0x75)
check("same purse and bag", zenny() % 5 == 1 and rd8(0x5060) == 0x1F and rd8(0x5061) == 1)
