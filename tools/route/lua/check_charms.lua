-- Scarf and Collar (src/bof2_battles.c), and Smoke, which shares a hook with it: steps to a battle. From late45.
-- A script with PART = 1, 2, 3 or 4 before this one runs only that part (about a minute each).
local function opt(v) if game.command("option", v) == false then fail(v) end end
local function w8(a, v) mainmemory.write_u8(a, v) end
local REC, GEAR, COLLAR, SCARF = 0x51E0, 0x105E, 0x44, 0x45
opt("RandomBattles=0") opt("ScarfCollar=0") opt("DeSmoke=0")
frames(4)
-- A place to walk to and fro.
local back, dir = { Up = "Down", Down = "Up", Left = "Right", Right = "Left" }, nil
for _, d in ipairs{ "Down", "Up", "Left", "Right" } do local x, y = pos() step(d) local u, v = pos() if u ~= x or v ~= y then dir = d break end end
if not dir then fail("nowhere to walk") end
savestate.saveslot(9) frames(1)
local function wear(gear)                               -- gear[member 0..3] = the first extra
  for i = 0, 3 do for k = 0, 2, 2 do w8(GEAR + 0xA0 * i + k, 0) w8(REC + 64 * i + 0x1E + k, 0) end end
  for i, id in pairs(gear) do w8(GEAR + 0xA0 * i, id) w8(REC + 64 * i + 0x1E, id) end
end
local function steps(cap)
  local d = back[dir]
  for i = 1, cap do step(d) d = back[d] if in_battle() or rd8(A_REQ) == 4 then return i end end
  return cap
end
local function mean(gear, n, smoke)                     -- its own dice for each try, the same ones for every case
  local sum = 0
  for i = 1, n or TRIES or 24 do
    opt("RandomBattles=0") savestate.loadslot(9) frames(1) w8(A_STEPS, 0) wear(gear) w8(0x12F2, smoke or 0) frames(5 + i % 8) mainmemory.write_u16_le(0xD6, (i * 40503 + 7) & 0xFFFF)
    opt("RandomBattles=" .. (RATE or 3)) sum = sum + steps(300)
  end
  return sum / (n or TRIES or 24)
end
if (PART or 1) == 1 then
local n = 40
local none, front, third, bell = mean({}, n), mean({ [0] = SCARF }, n), mean({ [2] = SCARF }, n), mean({ [0] = COLLAR }, n)
print(string.format("original: nothing %.1f, scarf in front %.1f, scarf third %.1f, collar in front %.1f", none, front, third, bell))
check("the original looks only at the one in front", third == none and front > none and bell < none)
check("the original's scarf does little", front < 1.7 * none)
end
if (PART or 2) == 2 then
local none = mean{}
opt("ScarfCollar=1")
local none1, front1, third1, bell1, bell3 = mean{}, mean{ [0] = SCARF }, mean{ [2] = SCARF }, mean{ [0] = COLLAR }, mean{ [3] = COLLAR }
print(string.format("switched on: nothing %.1f, scarf in front %.1f, scarf third %.1f, collar in front %.1f, collar fourth %.1f", none1, front1, third1, bell1, bell3))
check("without either nothing changes", none1 == none)
check("a scarf on anyone about doubles the steps", front1 == third1 and front1 > 1.6 * none and front1 < 2.5 * none)
check("a collar on anyone about halves them", bell1 == bell3 and bell1 < 0.65 * none and bell1 > 0.4 * none)
end
if (PART or 3) == 3 then
opt("ScarfCollar=1")
local none = mean({}, 12)
check("one of each cancel out", mean({ [0] = SCARF, [1] = COLLAR }, 12) == none)
check("two scarves are one", mean({ [0] = SCARF, [1] = SCARF }, 12) == mean({ [0] = SCARF }, 12))
RATE = 4 local twice = mean({ [1] = SCARF }, 12) RATE = 3
print(string.format("2x battles and a scarf %.1f", twice)) check("2x battles and a scarf are normal", math.abs(twice - none) < 0.01)
local weak = mean({}, 12, 60) local both = mean({ [1] = SCARF }, 12, 60)
print(string.format("under Smoke: nothing %.1f, scarf %.1f", weak, both)) check("Smoke still works, and a scarf adds to it", weak > none and both > weak)
-- Smoke stops battles, with and without the other switch
for _, v in ipairs{ 0, 1 } do
  opt("ScarfCollar=" .. v) opt("DeSmoke=1")
  opt("RandomBattles=0") savestate.loadslot(9) frames(1) wear{ [0] = COLLAR } w8(A_STEPS, 0) w8(0x12F2, 128) opt("RandomBattles=3")
  check("no battle in 90 steps under Smoke, ScarfCollar " .. v, steps(90) == 90)
  opt("DeSmoke=0")
end
end
if (PART or 4) == 4 then
-- What is put on in the menu is what counts: the copies follow the records when it closes.
opt("RandomBattles=0") savestate.loadslot(9) frames(1) wear{} frames(20)
press("X", 4, 60) check("the menu is open", not free()) w8(REC + 128 + 0x1E, SCARF) press("B", 4, 60) press("B", 4, 60) wait_until(free, 300, "the menu closes")
print("third member's copy after the menu: " .. string.format("%02X", rd8(GEAR + 0x140))) check("gear changed in the menu counts", rd8(GEAR + 0x140) == SCARF)
end
opt("ScarfCollar=0") opt("RandomBattles=3")
