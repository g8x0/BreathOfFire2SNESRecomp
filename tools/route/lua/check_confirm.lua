-- Confirm button (src/bof2_confirm.c): pad A and B change places and back. "pad" answers for pad A, B, X, Y;
-- 6 is SNES A, 7 is SNES B. PLAIN: the player's own map, if config.ini has another one than the default.
local function pad() return game.command("pad", "") end
local plain = PLAIN or "7 6 9 8"
local a, b, x, y = plain:match("(%S+) (%S+) (%S+) (%S+)")
local swap = { ["6"] = "7", ["7"] = "6" }
local swapped = table.concat({ swap[a] or a, swap[b] or b, swap[x] or x, swap[y] or y }, " ")
game.command("option", "ConfirmButton=0")
check("the map as bound", pad() == plain, tostring(pad()))
game.command("option", "ConfirmButton=1")
check("A and B swapped", pad() == swapped, tostring(pad()))
game.command("option", "ConfirmButton=0")
check("and back", pad() == plain, tostring(pad()))
