-- Mouse on the screens before play: a whole new game set up with nothing else (src/bof2_mouse.c). From power-on.
local COUNT, NAME = 0x1D69, 0x1D6A
local function mouse(v) return game.command("mouse", v) end
local function lit() return mouse("") end
local function click(x, y, wait) mouse(string.format("move %d %d", x * 8 + 4, y * 8 + 6)) mouse("click") frames(wait or 90) end
game.command("option", "Mouse=1")
wait_until(function() return map() == 0x26C and rd16(0x0D96) == 0x26C end, 3000, "title screen")
for _ = 1, 40 do if lit() ~= "none" then break end press("Start", 4, 60) end
frames(60)
check("file menu", lit() == "4 4 10 2", lit())
click(6, 4)                                            -- New Game
click(20, 6, 120)                                      -- No.2
check("the alphabet", rd16(NAME) == 0xFFFF and lit() == "4 10 1 2", lit())
click(8, 16, 60) click(22, 18, 90) click(14, 18, 90)   -- R y u
check("typed", rd8(NAME) == 0x52 and rd8(NAME + 1) == 0x79 and rd8(NAME + 2) == 0x75, string.format("%X %X %X", rd8(NAME), rd8(NAME + 1), rd8(NAME + 2)))
click(27, 24, 120)                                     -- End
wait_until(function() return rd8(0x500A) == 1 end, 300, "options")
click(13, 6, 60)
check("message speed Fast", rd8(0x500A) == 2)
click(15, 18, 150)                                     -- End
click(6, 4) click(20, 6, 200)                          -- Game Start, No.2
wait_until(function() return map() == 0x260 end, 900, "prologue")
check("file 2 is played", rd8(0x1D75) == 2)
for _ = 1, 220 do if map() ~= 0x260 then break end mouse("click") frames(24) end
check("a click turns the page", map() ~= 0x260)
