-- The demon in the cave, the second title card and ten years later.
travel(26, 38)                                         -- the demon stops Ryu here; its battle cannot be won
for _ = 1, 600 do
  if map() ~= 0x20 then break end
  if in_battle() then fight() elseif free() then frames(20) else press("A", 2, 12) end
end
wait_until(function() return map() ~= 0x20 end, 6000, "after the demon")
wait_until(function() return map() == 0x262 and free() end, 12000, "title card")
for _ = 1, 60 do if map() ~= 0x262 then break end press("Start", 3, 57) press("A", 3, 57) end
wait_until(function() return map() == 0x8E and free() end, 6000, "ranger office")
talk_out(12000, 200)
check("ten years later in HomeTown", map() == 0x8E)
