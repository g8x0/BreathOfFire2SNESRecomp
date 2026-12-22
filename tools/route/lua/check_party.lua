-- Change party on the way (src/bof2_party.c). Start from late45: nine members, at a Dragon God.
local function opt(v) game.command("option", v) end
opt("RandomBattles=0") opt("TextSpeed=2") opt("PartyChange=1")
local REC = 0x51E0
local function record(i) local s = "" for j = 0, 63 do s = s .. string.format("%02X", rd8(REC + 64 * i + j)) end return s end
local function party() return string.format("%d %d %d %d", rd8(0x5050), rd8(0x5051), rd8(0x5052), rd8(0x5053)) end
local function screen() return mode() == 6 and rd8(0x1CCE) == 1 end
local function allowed() return game.command("party", "") == "1" end
local function idle() wait_until(free, 600, "field") frames(70) end   -- the original waits a moment after a menu
local function open() game.command("party", "") wait_until(screen, 200, "party screen") frames(120) end
idle()
-- B leaves everything as it was
local was, x, y, here = {}, rd8(A_X), rd8(A_Y), map()
for i = 0, 8 do was[i] = record(i) end
open() press("B", 4, 30) idle()
check("B: same place", x == rd8(A_X) and y == rd8(A_Y) and map() == here)
for i = 0, 8 do check("B: record " .. i, record(i) == was[i]) end
-- another party; and one pick taken back
local function choose(...)
  open()
  local list, at = {}, 0
  for i = 0, 8 do list[rd8(REC + 64 * i + 6)] = i end
  for _, id in ipairs { ... } do
    while at ~= list[id] do local d = list[id] > at press(d and "Down" or "Up", 3, 14) at = at + (d and 1 or -1) end
    press("A", 4, 30)
  end
end
choose(6, 1) press("B", 4, 30) press("B", 4, 30)   -- the first press only wakes the list, as in the original
check("B takes back one pick", mode() == 6 and rd8(0x5055) == 6 and rd8(0x5056) == 0xFF)
for _ = 1, 8 do if mode() == 6 then press("B", 4, 40) end end idle() check("then leaves", party() == "0 2 7 4", party())
choose(6, 1, 3) press("A", 4, 120) press("Up", 4, 20) press("A", 4, 60) idle()
check("new party", party() == "0 6 1 3", party())
for i, id in ipairs { 0, 6, 1, 3 } do check("record " .. i .. " is member " .. id, rd8(REC + 64 * (i - 1) + 6) == id and rd8(0x1046 + 0xA0 * (i - 1)) == id) end
local sum = 0 for i = 0, 8 do sum = sum + 2 ^ rd8(REC + 64 * i + 6) end check("all nine are there", sum == 511)
savestate.saveslot(9) frames(5) savestate.loadslot(9) frames(5) check("save state keeps it", party() == "0 6 1 3")
press("Left", 30, 30) check("they walk", rd8(A_X) ~= x) press("Right", 30, 30)
battle(0x24) for _ = 1, 400 do if not in_battle() then break end press("A", 3, 12) end
wait_until(free, 900, "field after battle") idle() check("and fight", party() == "0 6 1 3")
-- the world map
to_world()
x, y = rd8(A_X), rd8(A_Y) open() press("B", 4, 30) idle() check("opens on the world map", map() == 0 and x == rd8(A_X) and y == rd8(A_Y))
press("Down", 20, 30) check("and walks on", rd8(A_Y) > y)
-- Start only with the third choice
press("Start", 4, 200) check("Start does nothing", mode() == 2)
opt("PartyChange=2") press("Start", 4, 200) check("Start opens it", screen()) press("B", 4, 30) idle()
-- refusals
local function without(what, a, v) local old = rd8(a) mainmemory.write_u8(a, v) check("refused: " .. what, not allowed()) mainmemory.write_u8(a, old) check("allowed again", allowed()) end
without("no Township", 0x55C6, 0) without("a party of three", 0x5053, 0xFF) without("a guest", REC + 4, 0x80)
if map() < 256 then without("a place of the story", A_MAP, 0x5D) end
for i = 4, 8 do was[i] = rd8(REC + 64 * i + 4) mainmemory.write_u8(REC + 64 * i + 4, 0x80) end check("refused: four members", not allowed())
for i = 4, 8 do mainmemory.write_u8(REC + 64 * i + 4, was[i]) end
opt("PartyChange=0") game.command("party", "") press("Start", 4, 200) check("off: nothing", mode() == 2)
