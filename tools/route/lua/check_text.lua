-- Text speed (src/bof2_text.c): the same messages at each speed, pages and choices kept. Start from 7_save, where
-- he stands at the statue: its talk has pages, a choice and the saving itself.
local ENGINE, CUR = 0x1C80, 0x1C88
-- Reads one conversation. Returns the frames spent writing letters, the longest run of letters in one frame, and
-- every page as text (the tilemap rows of the box), so two speeds can be compared letter for letter.
local function read(speed)
  game.command("option", "TextSpeed=" .. speed)
  savestate.loadslot(9) emu.frameadvance()
  press("A", 3, 0)
  local writing, best, pages, last, idle = 0, 0, {}, rd16(CUR), 0
  for _ = 1, 12000 do
    local st = rd8(ENGINE)
    if free() then idle = idle + 1 if idle > 30 then break end else idle = 0 end
    if st == 2 or st == 4 then writing = writing + 1 end
    local c = rd16(CUR)
    if c > last and c - last < 0x40 then best = math.max(best, (c - last) // 2) end
    last = c
    if st == 6 or st == 8 or st == 0x0C then
      local t = {}
      for a = 0x2400, 0x2800, 2 do t[#t + 1] = string.format("%03x", rd16(a) & 0x3FF) end
      pages[#pages + 1] = st .. table.concat(t)
      press("A", 2, 10)
      last = rd16(CUR)
    else emu.frameadvance() end
  end
  return writing, best, pages
end
walk_to(59, 52) face(1) frames(20)
savestate.saveslot(9) emu.frameadvance()
local w0, b0, p0 = read(0)
local w1, b1, p1 = read(1)
local w2, b2, p2 = read(2)
game.command("option", "TextSpeed=0")
print(string.format("frames writing %d / %d / %d, letters a frame %d / %d / %d, pages %d / %d / %d", w0, w1, w2, b0, b1, b2, #p0, #p1, #p2))
check("fast is faster, instant faster still", w1 < w0 / 2 and w2 < w1)
check("original writes one letter a frame at most", b0 <= 1)
check("the same pages", #p0 == #p1 and #p0 == #p2)
