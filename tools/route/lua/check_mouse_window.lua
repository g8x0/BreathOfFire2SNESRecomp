-- Mouse: a yes-or-no question, pointed at in window coordinates (src/bof2_mouse.c). From 6_menu. The window's size, the
-- picture's width and how wide a pixel is come from WIN_W, WIN_H, PIC_W and PAR (run after a line that sets them).
local function mouse(v) return game.command("mouse", v) end
local function lit() return mouse("") end
game.command("option", "Mouse=1")
frames(10)
local k = math.min(WIN_W / (PIC_W * PAR), WIN_H / 224)
if WHOLE then k = math.floor(k) end
local left, top = (WIN_W - PIC_W * PAR * k) / 2, (WIN_H - 224 * k) / 2
local bad = 0
for _, p in ipairs{ { 4, 4 }, { 128, 112 }, { 250, 220 }, { 36, 190 }, { 126, 190 } } do
  local wx, wy = left + ((PIC_W - 256) / 2 + p[1] + 0.5) * PAR * k, top + (p[2] + 0.5) * k
  local got = mouse(string.format("window %d %d", math.floor(wx + 0.5), math.floor(wy + 0.5)))
  local x, y = got:match("(%-?%d+) (%-?%d+)")
  if not x or math.abs(x - p[1]) > 1 or math.abs(y - p[2]) > 1 then bad = bad + 1 print(got, " not ", p[1], ",", p[2]) end
end
check("window to picture", bad == 0)
local function at(cx, cy)   -- a cell, by way of the window
  local wx, wy = left + ((PIC_W - 256) / 2 + cx * 8 + 4) * PAR * k, top + (cy * 8 + 6) * k
  mouse("move " .. mouse(string.format("window %d %d", math.floor(wx), math.floor(wy))))
end
leave() walk_to(59, 52) face(1) press("A", 3, 40)
mouse("move 100 60")
for _ = 1, 60 do if lit() ~= "none" then break end mouse("click") frames(40) end
check("a question", lit() == "4 23 3 2", lit())
at(15, 23) frames(60)
check("No", lit() == "15 23 2 2", lit())
at(20, 19) mouse("click") frames(60)
check("a click beside the answers does nothing", lit() == "15 23 2 2", lit())
at(5, 24) frames(60)
check("Yes", lit() == "4 23 3 2", lit())
at(15, 23) mouse("click") frames(60)
check("No taken", lit() ~= "15 23 2 2", lit())
