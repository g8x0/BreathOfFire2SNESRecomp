-- Playing on after the end (src/bof2_definitive.c): the credits' last steps, then a button. From late45. PICS: pictures.
local function opt(v) game.command("option", v) end
local function w8(a, v) mainmemory.write_u8(a, v) end
opt("TextSpeed=2") opt("RandomBattles=0")
local function shot(n) if PICS then game.command("shot", PICS .. n .. ".bmp") frames(1) end end
savestate.saveslot(6) frames(3)
for on = 0, 1 do
  savestate.loadslot(6) frames(3)
  opt("DeEnding=" .. on)
  w8(0x0C8C, 10) w8(0x0C8D, 6) w8(0x0C8E, FROM or 0x11) w8(0x0C8F, 1) w8(0x0C90, 0)
  local f0 = emu.framecount()
  while rd8(0x0C8E) < 0x18 do
    emu.frameadvance()
    if emu.framecount() - f0 > 9000 then fail(string.format("the end did not come, step %02X", rd8(0x0C8E))) end
  end
  frames(300) shot("end" .. on)
  press("A", 4, 200) shot("after" .. on)
  if on == 0 then check("off: the picture stays", rd8(0x0C8C) == 10 and rd8(0x0C8E) == 0x18, string.format("%d %02X", rd8(0x0C8C), rd8(0x0C8E)))
  else
    wait_until(free, 900, "the world") frames(400) print("map " .. string.format("%X", map()) .. " at " .. table.concat({ pos() }, ","))
    check("the world map", map() == 0) check("chapter 9", rd8(0x0C8C) == 9 and rd8(0x0C8D) == 0) check("Infinity", rd16(0x5540) == 300 and rd16(0x5542) == 250)
    print("Ryu's attack " .. rd16(0x51E0 + 0x22)) check("the sums have it", rd16(0x5202) > 300)
    shot("world")
    local x, y = pos() for _, d in ipairs{ "Down", "Right", "Up", "Left" } do step(d) end
    wait_until(free, 600, "standing") while select(2, pos()) < 103 do step("Down") end
    walk(function(u, v) return u == 166 and v == 103 end, "the town's door") press("Up", 24, 60) wait_until(free, 900, "the town")
    check("into HomeTown", map() == 2, string.format("%X", map())) frames(120) shot("town") leave() wait_until(free, 900, "the world again") frames(120)
    check("and out again", map() == 0) check("the ground is drawn", rd8(0x0E63) == 0) check("no event", rd16(0x0C91) == 0)
    press("X", 3, 120) shot("menu") press("B", 3, 120) wait_until(free, 600, "the menu closed")
    battle(0x20) frames(300) shot("battle") check("a battle starts", in_battle())
  end
end
opt("DeEnding=0")
