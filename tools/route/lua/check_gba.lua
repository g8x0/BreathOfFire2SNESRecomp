-- GBA portraits. Needs GBA_ROM and PORTRAIT_PATCH (the player's own files; copies outside the repository) and any save
-- with a party. Reads the cartridge image and what the menu puts on the screen.
local PLACES = { { 0x86F80, 0x80 }, { 0x874E0, 0x1C0 }, { 0x88E60, 0x80 }, { 0x1DAD7E, 9213 }, { 0x1E2B38, 0x300 } }
local function sum()                                     -- everything the option may change
  local a, b = 1, 0
  for _, p in ipairs(PLACES) do
    for i = 0, p[2] - 1 do
      a = (a + rom8(p[1] + i)) % 65521 b = (b + a) % 65521
      if i % 1500 == 1499 then emu.frameadvance() end
    end
  end
  return b * 65536 + a
end
local function gba(s) local r = game.command("gba", s or "") frames(3) return r end
local function opt(s) game.command("option", s) frames(3) end

-- The sheet as the game's unpacker reads it ($C0:4E40), and where it stops.
local function unpack_sheet()
  local a, e1, n, s = 0x1DAD80, rom8(0x1DAD7E), 0, 1
  while n < 0x2400 do
    if rom8(a) == e1 then for i = 1, 16 do s = (s * 31 + rom8(a + i)) % 4294967291 end a = a + 17
    else
      local f, m = rom8(a), rom8(a + 1) << 8 | rom8(a + 2) a = a + 3
      for i = 15, 0, -1 do
        local v = f
        if m >> i & 1 == 1 then v = rom8(a) a = a + 1 end
        s = (s * 31 + v) % 4294967291
      end
    end
    n = n + 16
    if n % 1024 == 0 then emu.frameadvance() end
  end
  return s, a
end

opt("Portraits=0") gba("rom -") gba("patch -")
local snes = sum()
opt("Portraits=1")
check("without a file nothing changes", sum() == snes)
gba("patch " .. GBA_ROM) gba("rom " .. PORTRAIT_PATCH)
check("wrong files are refused", gba() == "GBA ROM: NOT THE USA ONE, PORTRAIT PATCH: NOT THE USA ONE", gba())
check("and change nothing", sum() == snes)
gba("rom -")
gba("patch " .. PORTRAIT_PATCH)
local patch = sum()
check("the patch, in its zip", patch == 0x04908978, string.format("%08X", patch))
gba("rom " .. GBA_ROM)
local rom = sum()
check("the GBA ROM comes first", rom ~= patch and rom ~= snes)
local _, stop = unpack_sheet()
check("the packed sheet ends inside its place", stop <= 0x1DD17B, string.format("%X", stop))
opt("GbaColors=0")
check("colors as on the GBA", sum() ~= rom)
opt("GbaColors=1")
check("corrected again", sum() == rom)
savestate.saveslot(9) emu.frameadvance()
opt("Portraits=0")
check("off is the original", sum() == snes)
savestate.loadslot(9) frames(5)
check("a save made with it on, loaded with it off", sum() == snes)
savestate.saveslot(9) emu.frameadvance() opt("Portraits=1") savestate.loadslot(9) frames(5)
check("and the other way round", sum() == rom)
opt("Portraits=0")
