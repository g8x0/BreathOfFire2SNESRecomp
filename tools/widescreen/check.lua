-- Pictures for check.py. OUT, STATE, MAPS (list or nil = every map a door leads to), WALK (steps) and GROUNDS
-- (battle scenes) are set by it. Prints "shot <name> <map> <report>" per picture.
local function shot(name)
  local s = game.command("wide", "")
  game.command("shot", OUT .. name .. ".bmp")
  print(string.format("shot %s %03X frame=%d %s", name, map(), emu.framecount(), s))
end
local function walk_and_look(m)
  local n = 0
  local t = string.format("%03X", m)
  shot(t .. "-0")
  for _, d in ipairs{ "Right", "Left", "Down", "Up" } do
    local dead = 0
    for i = 1, WALK do
      local x, y = pos()
      mainmemory.write_u8(A_STEPS, 0)
      for _ = 1, 8 do joypad.set(btn(d), 1) emu.frameadvance() end
      if map() ~= m or not free() then return end
      local a, b = pos()
      dead = (a == x and b == y) and dead + 1 or 0
      if dead > 3 then break end
      if i % 8 == 0 then n = n + 1 shot(t .. "-" .. n) end
    end
  end
end
if not MAPS then MAPS = {} for m in pairs(entrances()) do MAPS[#MAPS + 1] = m end table.sort(MAPS) end
for _, m in ipairs(MAPS) do
  local e = entrances()[m]
  savestate.load(STATE) frames(3)
  local r = tp(m, e[1], e[2], e[3], true)
  if r == nil then print(string.format("skip %03X did not load", m))
  else
    frames(12)
    for _ = 1, 40 do                                   -- some maps come up from black
      if not string.find(game.command("wide", ""), "black") then break end
      frames(12)
    end
    if r and free() then walk_and_look(m) else shot(string.format("%03X-0", m)) end
  end
end
for _, bg in ipairs(GROUNDS) do
  savestate.load(STATE) frames(3)
  if battle(0x10, bg, true) then
    frames(150) shot(string.format("%03X-b0", bg))
    for i = 1, 3 do press("A", 3, 30) end              -- the first attacks
    for i = 1, 4 do frames(25) shot(string.format("%03X-b%d", bg, i)) end
  else print(string.format("skip %03X no battle", bg)) end
end
