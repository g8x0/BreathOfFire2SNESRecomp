-- Power-on to the first control of Ryu: title, New Game, slot 1, name "Ryu", Fast text, prologue text.
-- Needs an empty battery save (luaroute.py --fresh).
local COUNT, NAME, COL, ROW = 0x1D69, 0x1D6A, 0x1D5E, 0x1D5F   -- name entry: letters typed, buffer, cursor
local EMPTY = OWN_CODE and 0 or 0xFFFF
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
for _ = 1, 40 do                                       -- Start skips the logos, then opens the file menu
  if rd8(COUNT) ~= 0 then break end
  press("Start", 4, 60)
end
check("file menu", rd8(COUNT) ~= 0)
for _ = 1, 20 do                                       -- New Game > No.1
  if rd8(COUNT) == 0 and rd16(NAME) == EMPTY then break end
  press("A", 4, 90)
end
check("name entry", rd8(COUNT) == 0 and rd16(NAME) == EMPTY)
local function letter(col, row)
  for _ = 1, 60 do
    local x, y = rd8(COL), rd8(ROW)
    if x == col and y == row then press("A", 4, 20) return end
    press(y < row and "Down" or y > row and "Up" or x < col and "Right" or "Left", 3, 8)
  end
  fail("letter cursor")
end
if OWN_CODE and OWN_CODE ~= "de" then letter(4, 1) letter(11, 3) letter(7, 3)   -- R y u on its 13-letter rows
else letter(2, 3) letter(9, 4) letter(5, 4) end
check("name typed", rd8(NAME) == 0x52 and rd8(NAME + 1) == 0x79 and rd8(NAME + 2) == 0x75)
press("Start", 4, 90)
wait_until(function() return rd8(0x500A) == 1 end, 300, "options")
press("Left", 4, 20) press("A", 4, 20)
check("message speed Fast", rd8(0x500A) == 2)
for _ = 1, OWN_CODE and 4 or 3 do press("Down", 4, 10) end   -- to End
press("A", 4, 120)
for _ = 1, 20 do                                       -- Game Start > No.1
  if map() ~= 0x26C then break end
  press("A", 4, 90)
end
check("prologue", map() == 0x260)
for _ = 1, 400 do
  if map() == 0x76 and free() then break end
  press("A", 3, 20)
end
wait_until(function() return map() == 0x76 and free() end, 300, "Ryu's room")
talk_out(3000, 60)
check("hero is Ryu", hero_is_ryu())
check("field control", free())
