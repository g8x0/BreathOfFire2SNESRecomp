-- A picture of every page of some conversations at each text speed, for tools/route/text_pages.py. A translation with its
-- own code draws its letters into video memory, so only the picture shows a lost one. Start from 7_save, after a script
-- that sets OUT to a folder.
local ENGINE = 0x1C80
local function read(name, speed)
  local n, idle = 0, 0
  for _ = 1, 6000 do
    local st = rd8(ENGINE)
    if free() or rd16(0x0D96) == 0x263 then idle = idle + 1 if idle > 30 then break end else idle = 0 end
    if (st == 6 or st == 8 or st == 0x0C) and not free() then
      frames(5) n = n + 1
      game.command("shot", string.format("%s/%s_%d_%02d.bmp", OUT, name, n, speed)) frames(2)
      press("A", 2, 10)
    else emu.frameadvance() end
  end
  print(string.format("%s at speed %d: %d pages", name, speed, n))
  return n
end
savestate.saveslot(9) emu.frameadvance()
local PLACES = { { "statue" }, { "weapons", 0x87, 0, 2 }, { "items", 0x88, 0, 2 } }
for n = 0, 9 do PLACES[#PLACES + 1] = { "town" .. n, 2, n, 1 } end
local total = 0
for _, t in ipairs(PLACES) do
  local pages, there = {}, true
  for speed = 0, 2 do
    savestate.loadslot(9) emu.frameadvance()
    game.command("option", "TextSpeed=0")
    if t[2] and t[2] ~= map() then tp(t[2]) end
    game.command("option", "TextSpeed=" .. speed)
    if t[2] then there = pcall(talk, t[3], t[4]) else press("A", 3, 0) end
    if not there then break end                          -- somebody he cannot reach here
    pages[speed] = read(t[1], speed)
  end
  if there then
    total = total + pages[0]
    check(t[1] .. ": as many pages at each speed", pages[0] == pages[1] and pages[0] == pages[2])
  end
end
game.command("option", "TextSpeed=0")
check("pages to compare", total > 5, total)
