-- What the robot keeps an eye on while it plays: runs inside every frame. OUT is the folder for evidence.
-- A finding is reported once per kind and place, with a save state, a picture and the last things the robot did.
bugs, album, album_n = {}, {}, 0
local seen = {}
local real, n = emu.frameadvance, 0
local seam = 0
local same, last_sum, black, side = 0, "", 0, { 0, 0 }
-- The bridge takes one save or load a frame: a second one waits.
local asked = -1
for _, f in ipairs{ "save", "load", "saveslot", "loadslot" } do
  local call = savestate[f]
  savestate[f] = function(...)
    if n == asked then real() n = n + 1 end
    asked = n
    return call(...)
  end
end
function bug(kind, detail, where)
  local k = kind .. (where or string.format("-%03X", map()))
  if bugs[k] then return end
  bugs[k] = true
  game.command("shot", OUT .. k .. ".bmp")
  savestate.save(OUT .. k .. ".sav")
  print("BUG " .. k .. ": " .. detail .. " | " .. diag())
  print("  before: " .. table.concat(history, " / ", math.max(1, #history - 7)))
end
local function look()
  local v = {}
  for w in string.gmatch(game.command("look", ""), "%S+") do v[#v + 1] = w end
  if #v < 8 then return end
  local bright, l, lc, m, mc, r, rc = tonumber(v[1]), tonumber(v[2]), tonumber(v[3]), tonumber(v[4]), tonumber(v[5]), tonumber(v[6]), tonumber(v[7])
  if v[8] == last_sum and emu.framecount() - THINKING > 60 then same = same + 1 else same, last_sum = 0, v[8] end
  if bright <= 0 or m >= 100 then black = black + 1 else black = 0 end
  if black == 80 then bug("black", "nothing on the screen for 40 seconds") end
  if same == 240 and black == 0 then bug("still", "the picture has not changed for two minutes") end
  -- a side of one colour beside a middle that is a full picture (a small room in the dark has black in the middle too; 26C: name entry)
  local md = mode()
  for i, s in ipairs{ { l, lc }, { r, rc } } do
    if (md == 2 or md == 4 or md == 8) and bright == 15 and s[1] >= 99 and m < 45 and not (s[2] == 0 and m >= 12) and rd16(0x0D96) < 0x263 then side[i] = side[i] + 1 else side[i] = 0 end
    if side[i] == 6 then bug(i == 1 and "blank-left" or "blank-right", string.format("side %d%% of colour %d, middle %d%%", s[1], s[2], m), md == 8 and string.format("-battle%03X", rd16(0x0CA8)) or nil) end
  end
  -- the wide sides are drawn from a place of their own: it must be the one the game's picture shows
  local cx, cy = game.command("wide", ""):match("^field .-camera=(%d+),(%d+)")
  if cx then
    local function d(p, q) return math.abs((p - q + 2048) % 4096 - 2048) end
    local x, y = rd16(0x0D34) // 16 - 0x78 + rd16(0x0E57), rd16(0x0D36) // 16 - 0x68 + rd16(0x0E59)
    seam = math.max(d(cx, x), d(cy, y)) >= 8 and seam + 1 or 0
    if seam == 6 then bug("seam", string.format("the sides are %d,%d pixels off the middle", d(cx, x), d(cy, y))) end
  end
  -- one small picture per place and kind of screen, for a look at everything on a page or two
  if ALBUM and bright == 15 and black == 0 then
    local k = string.format("%03X-%d", md == 8 and rd16(0x0CA8) or map(), md)
    seen[k] = (seen[k] or 0) + 1                         -- the world, water and battles never stand still
    if (same >= 1 or seen[k] >= 5) and not album[k] and album_n < 400 then album[k] = true album_n = album_n + 1 game.command("shot", OUT .. "album/" .. k .. ".bmp") end
  end
end
local over = {}
local function sane()                                   -- numbers no player should see
  if mode() ~= 2 and mode() ~= 8 then return end
  for i, p in ipairs(members()) do
    if p.level == 0 or p.level > 99 or p.id > 9 then bug("party", string.format("member %d: id %d level %d", i, p.id, p.level)) end
    over[i] = (p.hp > p.max or p.ap > p.apmax) and (over[i] or 0) + 1 or 0          -- a level up writes one before the other
    if over[i] == 3 then bug("hp", string.format("member %d: HP %d of %d, AP %d of %d", i, p.hp, p.max, p.ap, p.apmax)) end
  end
end
emu.frameadvance = function()
  real()
  n = n + 1
  if n % 30 == 0 then look() end
  if n % 300 == 0 then sane() end
end
