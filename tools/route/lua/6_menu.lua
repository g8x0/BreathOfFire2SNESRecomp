-- The field menu opens with X, shows its own scene and closes with B.
local presses = 0
for _ = 1, 5 do                                        -- the game ignores buttons for a moment after a screen closes
  if mode() == 6 then break end
  press("X", 3, 60) presses = presses + 1
end
print("  menu: X pressed " .. presses .. "x, $30=" .. rd8(0x30))
wait_until(function() return mode() == 6 and rd16(0x0D96) == 0x263 end, 300, "menu")
check("menu opens", mode() == 6)
frames(60)
for _ = 1, 10 do if free() then break end press("B", 3, 40) end
check("menu closes", free())
