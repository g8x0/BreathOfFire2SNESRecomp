-- Enemy HP: every random formation and every scripted battle has a gauge under each enemy that can be seen, damage
-- moves it, and with the option off nothing is drawn. Start it from a field save with a full party. Set FROM, TO
-- (random formations) and BFROM, BTO (scripted battles) before it to split the run.
local function gauges() return tonumber(game.command("gauges")) end
local function alive() local n = 0 for i = 0, 4 do if rd8(0x1400 + 0x80 * i) ~= 0 then n = n | 1 << i end end return n end
local function ready()
  for _ = 1, 180 do if rd8(0xF00) == 2 and rd8(0xF01) == 6 then break end frames(5) end
  frames(20)
end
savestate.saveslot(7) emu.frameadvance()
local bad, n = {}, 0
local function look(name)
  ready() n = n + 1
  if gauges() ~= alive() then bad[#bad + 1] = string.format("%s: enemies %X, gauges %X", name, alive(), gauges()) end
end
game.command("option", "EnemyHp=2")
for f = FROM or 0, TO or 0xFF, STEP or 1 do
  savestate.loadslot(7) emu.frameadvance() encounters(false)
  battle(f, nil, true) look(string.format("formation %02X", f))
end
check("a gauge for every enemy of the random battles", #bad == 0, #bad == 0 and n .. " battles" or table.concat(bad, "; "))

-- Scripted battles: $0CA7 is the battle's number. Not listed: $27 and $3C (the enemy is hidden until it acts),
-- $31 (the enemies drop in from above) and $46 (a scene without enemies).
bad, n = {}, 0
local skip = { [0x27] = true, [0x31] = true, [0x3C] = true, [0x46] = true }
for f = BFROM or 1, BTO or 0x48 do if not skip[f] then
  savestate.loadslot(7) emu.frameadvance() encounters(false)
  mainmemory.write_u8(0x0CA7, f) mainmemory.write_u16_le(0x0CA8, 0x2C0) mainmemory.write_u8(A_STEPS, 0)
  mainmemory.write_u8(A_REQ, 4)
  for _ = 1, 400 do if in_battle() then break end emu.frameadvance() end
  look(string.format("scripted battle %02X", f))
end end
check("a gauge for every enemy of the scripted battles", #bad == 0, #bad == 0 and n .. " battles" or table.concat(bad, "; "))

-- Off draws nothing at all; on again brings the same picture back.
savestate.loadslot(7) emu.frameadvance() encounters(false)
battle(0x0E) ready()
check("on", gauges() == alive())
game.command("option", "EnemyHp=0") emu.frameadvance() emu.frameadvance()
check("off", gauges() == 0)
game.command("option", "EnemyHp=1") emu.frameadvance() emu.frameadvance()
check("bars only", gauges() == alive())
