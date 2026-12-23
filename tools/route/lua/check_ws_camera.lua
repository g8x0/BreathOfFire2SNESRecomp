-- Widescreen: after a battle, a menu and a rebuilt picture the sides still belong to the picture in the middle. Start it on
-- a map that is mostly black (Mt. Rocko, map 26), with BOF2_WS=32:9. The camera the sides use is compared with the game's own.
local function own() return ((rd16(0x0D34) // 16) - 0x78 + rd16(0x0E57)) % 4096, ((rd16(0x0D36) // 16) - 0x68 + rd16(0x0E59)) % 4096 end
local function off()                                    -- how far the sides' camera is from the game's, or nil: no sides
  local l, x, y = game.command("wide"):match("^field (%d+).-camera=(%d+),(%d+)")
  if not l then return nil end
  local a, b = own()
  local function d(p, q) return math.abs((p - q + 2048) % 4096 - 2048) end
  return math.max(d(tonumber(x), a), d(tonumber(y), b))
end
local function same(what, n)
  local worst, seen = 0, 0
  for _ = 1, n or 90 do local o = off() if o then seen = seen + 1 worst = math.max(worst, o) end frames(1) end
  check("the sides fit the middle " .. what, seen > 0 and worst < 8, seen .. " pictures, off by " .. worst)
end
encounters(false)
same("at the start")
for i, d in ipairs{ 0, 60, -90, 40, -120, 75 } do        -- up and down, so that the tilemap lies differently each time
  if d ~= 0 then press(d > 0 and "Down" or "Up", math.abs(d), 4) end
  if not free() then talk_out() end
  battle(0x24) wait_until(in_battle, 600, "the battle")
  for _ = 1, 900 do if mode() ~= 8 then break end press("A", 2, 6) end
  same("after battle " .. i, 200) talk_out()
  press("X", 3, 120) for _ = 1, 8 do if free() then break end press("B", 3, 60) end
  same("after menu " .. i)
end
