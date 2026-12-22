-- The mouse on the GBA battle screen (src/bof2_mouse.c, Bof2GbaUiPoint). From late45. GBA_ROM: a copy of the player's
-- own file outside the repository. Places are pixels of the picture; the answers are the SNES game's own cells.
local function opt(v) game.command("option", v) end
local function mouse(v) return game.command("mouse", v) end
local function lit() return mouse("") end
local function pic(n) if OUT then game.command("shot", OUT .. n .. ".bmp") end end
local function settle() local same, last = 0, "" for _ = 1, 260 do emu.frameadvance() local l = lit() if l == last then same = same + 1 else same, last = 0, l end if same > 34 then break end end end
local function hover(what, x, y, want) mouse(string.format("move %d %d", x, y)) settle() check(what, lit() == want, lit() .. " not " .. want) end
local function click(x, y) mouse(string.format("move %d %d", x, y)) mouse("click") settle() frames(40) end
local function back() mouse("back") frames(60) end
game.command("gba", "rom " .. GBA_ROM)
opt("BattleUi=1") opt("Mouse=1") encounters(false)
battle(0x24) frames(150)
check("a battle", lit() == "18 20 4 2", lit())
hover("Guts", 120, 80, "18 22 4 2") pic("guts")
hover("Spl.", 130, 92, "18 24 4 2")
hover("Item", 120, 104, "18 26 4 2")
hover("the SNES box's place: stays", 150, 200, "18 26 4 2")
hover("Auto", 100, 90, "16 20 1 8")
hover("Run", 156, 70, "23 20 1 8")
hover("Atc.", 120, 67, "18 20 4 2")
click(120, 67)
check("whom to strike", lit() == "3 20 8 2", lit())
hover("the second name", 110, 164, "12 20 8 2") pic("target")
hover("the first enemy himself", 100, 58, "3 20 8 2")
back()
click(120, 92)
check("the spells", lit() == "3 20 8 2" or lit() == "2 20 8 2", lit()) pic("list")
hover("a spell on the right", 108, 64, "12 20 8 2")
click(108, 64)
check("whom to heal", lit():match(" 4 2$"), lit()) pic("friends")
hover("the third panel", 16 + 56 * 2 + 20, 205, "3 24 4 2")
hover("a friend himself", 212, 76, "3 24 4 2")
click(16 + 20, 205)
frames(60) check("the next is asked", lit() == "18 20 4 2", lit())
opt("BattleUi=0") frames(5)
hover("the SNES screen again", 156, 159 + 25 + 4, "18 24 4 2")
