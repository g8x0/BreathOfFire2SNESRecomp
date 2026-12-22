-- The options of the picture and the mouse: on, save, off, load, and the other way round, must play on as if they had
-- never been touched. From late45 or any field save.
local ALL = { "Mouse", "SmoothMotion", "Stats", "Timer" }
local function set(v) for _, o in ipairs(ALL) do game.command("option", o .. "=" .. v) end end
-- a sum of the game's state, the map and the save; a frame passes now and then because a script may only do so much in one
local function sum()
  local h = 0
  for a = 0, 0x7FFF do h = (h * 31 + rd8(a)) & 0xFFFFFFFF if a % 2048 == 2047 then emu.frameadvance() end end
  return h
end
local function play()
  press("Down", 20, 10) press("X", 3, 90) press("Down", 3, 20) press("A", 3, 60) press("B", 3, 60) press("B", 3, 90)
  press("Right", 20, 20) return sum()
end
encounters(false) frames(10)
local function from(slot, v) savestate.loadslot(slot) emu.frameadvance() if v then set(v) end return play() end
set(0) frames(5) savestate.saveslot(6) emu.frameadvance()
local off = from(6, 0)
check("the same steps twice", from(6, 0) == off)
check("switched on after loading", from(6, 1) == off)
savestate.loadslot(6) emu.frameadvance() set(1) savestate.saveslot(7) emu.frameadvance()
local on = from(7)
check("saved with them on, loaded with them on", on == from(7))
set(0) check("saved with them on, loaded with them off", from(7, 0) == on)
set(1) check("saved with them off, loaded with them on", from(6) == off)
