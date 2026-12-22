-- GBA battle screen. Needs GBA_ROM (the player's own file; a copy outside the repository) and a field save with a full
-- party. STEP sets how many of the 256 random formations are looked at (every one: STEP = 1, about 5 minutes).
local function opt(s) game.command("option", s) end
local function look() local w, h = game.command("gbaui"):match("^(.-) (%x+)$") return w, h end
local function ready()
  for _ = 1, 180 do if rd8(0xF00) == 2 and rd8(0xF01) == 6 then break end frames(5) end
  frames(20)
end
-- The same moment with a setting: the picture's sum.
local function moment(s) savestate.loadslot(8) emu.frameadvance() opt(s) frames(10) return select(2, look()) end

opt("BattleUi=0") game.command("gba", "rom -") game.command("gba", "patch -") frames(3)
savestate.saveslot(7) emu.frameadvance() encounters(false)
battle(0x21) ready()
savestate.saveslot(8) emu.frameadvance()
local snes = moment("BattleUi=0")
check("without a GBA ROM nothing changes", moment("BattleUi=1") == snes)
game.command("gba", "rom " .. GBA_ROM) frames(3)
check("off with a GBA ROM set is the SNES screen", moment("BattleUi=0") == snes)
local gba = moment("BattleUi=1")
check("on is another picture", gba ~= snes)
check("colors as on the GBA", moment("GbaColors=0") ~= gba)
check("corrected again", moment("GbaColors=1") == gba)

-- Every window by its own keys.
local function at(what, ...)
  for _, k in ipairs({ ... }) do press(k, 3, 40) end
  local w = look() check(what .. " window", w == what, w)
end
savestate.loadslot(8) frames(10)
at("commands") at("form", "L") at("defend", "R") at("commands", "Left") at("targets", "A") at("commands", "B")
at("list", "Down", "Down", "A") at("commands", "B")

-- The first enemy gone: the list starts at its second place.
savestate.loadslot(8) frames(10)
mainmemory.write_u8(0x1400, 0) at("targets", "A")

-- A whole fight, frame by frame: from the first command to the end no frame falls back to the SNES box.
savestate.loadslot(8) frames(10)
for _ = 1, 4 do press("A", 3, 40) press("A", 3, 40) end
local seen, lost, n = {}, 0, 0
for i = 1, 2400 do
  if not in_battle() then break end
  if i > 1200 and i % 60 == 0 then press("A", 3, 0) else emu.frameadvance() end
  local w = look() seen[w] = (seen[w] or 0) + 1 n = n + 1
  if w == "no box" then lost = lost + 1 end
end
local s = {} for k, v in pairs(seen) do s[#s + 1] = k .. " " .. v end table.sort(s)
check("a fight to its end", (seen.hit or 0) > 0 and (seen.message or 0) > 0, table.concat(s, ", "))

check("no frame of it shows the SNES box", lost == 0, lost .. " of " .. n)

-- Saves made with it on and loaded with it off, and the other way round.
savestate.loadslot(8) emu.frameadvance() opt("BattleUi=1") frames(10)
savestate.saveslot(9) emu.frameadvance()
opt("BattleUi=0") savestate.loadslot(9) frames(10) local a = select(2, look())
savestate.loadslot(8) emu.frameadvance() opt("BattleUi=0") frames(10) savestate.saveslot(6) emu.frameadvance()
savestate.loadslot(6) frames(10)
check("a save made with it on is the same game with it off", select(2, look()) == a)
opt("BattleUi=1") savestate.loadslot(6) frames(10) local b = select(2, look())
savestate.loadslot(9) frames(10)
check("and the other way round", select(2, look()) == b and a ~= b)

local bad, count = {}, 0
for f = 0, 255, STEP or 32 do
  savestate.loadslot(7) emu.frameadvance() encounters(false)
  battle(f, nil, true) ready() count = count + 1
  local w = look() if w ~= "commands" then bad[#bad + 1] = string.format("%02X: %s", f, w) end
end
check("the commands in the random battles", #bad == 0, #bad == 0 and count .. " battles" or table.concat(bad, "; "))
opt("BattleUi=0")
