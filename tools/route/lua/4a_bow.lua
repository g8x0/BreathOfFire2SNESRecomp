-- The nap at the dragon, the village that forgot, Bow, and the world map to the rain cave.
talk_out(8000, 100)
local napped = false
for _ = 1, 400 do                                      -- Yua and Ganer, then the nap (its own map, $260)
  if map() == 0x260 then napped = true press("A", 3, 20)
  elseif not free() then talk_out(8000, 60)
  elseif napped then break
  else talk(0) end
end
talk_out(3000, 150)
check("alone at the dragon", map() == 0x21 and rd8(A_OCC + FIRST_PERSON) < 0x80)
go(0x2A) leave() go(0xD1)
for _ = 1, 4 do                                        -- the new priest gives Ryu a bed
  if map() == 0x76 then break end
  if rd8(A_OCC + FIRST_PERSON) >= 0x80 then talk(0) end
  talk_out(8000, 200)
end
check("night at the church", map() == 0x76)
for _ = 1, 6 do                                        -- Bow robs the place, then waits by the stairs
  if rd8(A_OCC + FIRST_PERSON) < 0x80 then break end
  talk(0)
  talk_out(8000, 200)
end
leave()
check("church at night", map() == 0xD1)
leave() leave()
check("world map", map() == 0)
go(0x20)
check("rain cave", map() == 0x20)
