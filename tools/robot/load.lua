-- From the title into the first saved game.
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 6000, "title screen")
for _ = 1, 80 do if map() ~= 0x26C then break end press(rd8(0x1D69) == 0 and "Start" or "A", 4, 60) end
for _ = 1, 60 do if free() then break end press("A", 3, 40) end
frames(40)
check("a saved game", free())
print("SAY " .. diag() .. " " .. story_line())
