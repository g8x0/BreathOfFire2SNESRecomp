-- Second part of tools/route/check_palette.py, in a new start of the game: the list of packs is read at the start.
local function pal(v) return tonumber(game.command("palette", v)) end
local function both(where)
  pal("use off") emu.frameadvance() game.command("shot", OUT .. where .. "_off.bmp")
  check(where .. ": off, no palettes", pal("") == 0)
  check(where .. ": the pack loads", pal("use swap") > 8)
  emu.frameadvance() game.command("shot", OUT .. where .. "_on.bmp")
  check(where .. ": palettes matched", pal("") > 0, tostring(pal("")))
  pal("use off") emu.frameadvance() check(where .. ": off again", pal("") == 0)
end
frames(20) both("field")
encounters(false) battle(0x24) frames(150) both("battle")
