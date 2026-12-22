-- The sound and reading options never change the game: the same presses with everything off, with reading and
-- captions on, and after switching them on, saving, switching off and loading, leave the same work RAM.
-- Start from 7_save. The sound chip's own handshake bytes and the stack are left out.
walk_to(59, 52) face(1) frames(20)
savestate.saveslot(9) emu.frameadvance()
local function run(before)
  before()
  savestate.loadslot(9) emu.frameadvance()
  press("A", 3, 200) press("A", 3, 200) press("A", 3, 200) press("A", 3, 200) press("B", 3, 200)
  local sum = 0
  for a = 0x0200, 0xFEFE, 2 do
    sum = (sum * 31 + rd16(a)) & 0xFFFFFFFF
    if a % 0x1000 == 0 then emu.frameadvance() end   -- a script may only do so much in one frame
  end
  return sum
end
local function opt(s) game.command("option", s) end
local off = run(function() end)
local on = run(function() opt("ReadAloud=1") opt("Captions=1") end)
savestate.saveslot(8) emu.frameadvance()
local back = run(function() opt("ReadAloud=0") opt("Captions=0") savestate.loadslot(8) frames(5) end)
print(string.format("work RAM %08x off, %08x on, %08x off again", off, on, back))
check("reading and captions change nothing in the game", off == on and off == back)
