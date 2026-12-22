-- Mouse in the game's menus (src/bof2_mouse.c). From late45: field menus and a battle. Places are cells of 8 pixels.
local function opt(v) game.command("option", v) end
local function mouse(v) return game.command("mouse", v) end
local function lit() return mouse("") end
opt("Mouse=1") opt("RandomBattles=0")
local function px(x, y) return in_battle() and y >= 20 and 159 + (y - 20) * 25 // 4 + 4 or y * 8 + 6 end
local function move(x, y) mouse(string.format("move %d %d", x * 8 + 4, px(x, y))) end
local function settle(cap) local same, last = 0, "" for _ = 1, cap or 260 do emu.frameadvance() local l = lit() if l == last then same = same + 1 else same, last = 0, l end if same > 34 then break end end end
local function hover(what, x, y, want) move(x, y) settle() check(what, lit() == want, lit() .. " not " .. want) end
local function click(x, y, wait) move(x, y) mouse("click") settle() frames(wait or 60) end
local function back(n) for _ = 1, n or 1 do mouse("back") frames(60) end end
local function pic(n) if OUT then game.command("shot", OUT .. n .. ".bmp") end end

press("X", 3, 120)
check("the menu", lit() == "2 6 5 2", lit())
hover("down four", 3, 14, "2 14 5 2")
hover("up one", 4, 13, "2 12 5 2")
hover("nothing under it: stays", 4, 24, "2 12 5 2")
hover("the party beside it: stays", 16, 8, "2 12 5 2")
click(3, 6)                                            -- Items
check("Items opens", lit() == "2 16 5 2", lit())
hover("Trash", 3, 18, "2 18 5 2")
click(3, 16)
check("Use: the bag", lit() == "10 6 8 2", lit())
hover("right column, five down", 24, 17, "20 16 8 2")
hover("left column, one up", 12, 15, "10 14 8 2")
mouse("wheel 1") settle() check("wheel down", lit() == "10 16 8 2", lit())
mouse("wheel -2") settle() check("wheel up twice", lit() == "10 12 8 2", lit())
click(3, 18)                                           -- from the bag to the menu behind it
check("a menu behind", lit() == "10 6 8 2" or lit() == "2 18 5 2", lit())
back(4)

local function menu(row) for _ = 1, 10 do if free() then break end back() end check("back on the field", free()) frames(30) press("X", 3, 120) if row then click(3, row, 90) end end
menu(8)                                                -- Spell: whose
hover("a portrait", 10, 18, "14 16 4 2")
hover("another's numbers", 26, 9, "14 6 4 2")
click(16, 6)
check("the spells", lit() == "10 6 8 2", lit())
hover("Cure 2", 25, 10, "20 10 8 2")
menu(10) click(16, 6)                                  -- Equip, the first of the party
check("the slots", lit() == "2 20 4 2", lit())
hover("a slot by what is in it", 26, 22, "17 22 4 2")
hover("a slot by its name", 3, 25, "2 24 4 2")
menu(16)                                               -- Options
hover("Mono", 26, 10, "22 10 6 2")
hover("a title: stays on the line", 4, 14, "12 14 3 2")
click(15, 18, 60)                                      -- End
check("End leaves", free() or lit() == "2 16 5 2", lit())
menu()
click(3, 18, 90)
check("End closes the menu", free())

battle(0x24) frames(150)
check("a battle", lit() == "18 20 4 2", lit())
hover("Spl.", 19, 24, "18 24 4 2")
hover("Auto, by any letter", 16, 26, "16 20 1 8")
hover("Run", 23, 21, "23 20 1 8")
hover("Item", 20, 26, "18 26 4 2")
click(19, 20, 40)                                      -- Atc.
check("whom to strike", lit() == "3 20 8 2", lit())
hover("the second name", 14, 20, "12 20 8 2")
hover("the first enemy himself", 12, 7, "3 20 8 2")
hover("the second enemy himself", 7, 12, "12 20 8 2")
mouse("wheel -1") settle() check("the wheel goes sideways", lit() == "3 20 8 2", lit())
back()
check("right click goes back", lit() == "18 20 4 2", lit())
click(19, 24, 40)
hover("a spell", 13, 20, "12 20 8 2")
click(13, 20, 40)
check("whom to heal", lit():match(" 4 2$"), lit())
hover("a friend himself", 26, 9, "3 24 4 2")
hover("a friend's line", 20, 26, "3 26 4 2")
click(4, 20, 30)
check("the next is asked", lit() == "18 20 4 2", lit())
back(2)
click(23, 22, 200)                                     -- Run
for _ = 1, 40 do if not in_battle() then break end click(23, 22, 60) end
wait_until(free, 900, "field after the battle")

-- Off.
press("X", 3, 120)
local at = lit()
opt("Mouse=0") move(3, 14) mouse("click") frames(60)
check("off: nothing moves", lit() == at)
opt("Mouse=1") frames(60)
check("on again: nothing left over", lit() == at)
