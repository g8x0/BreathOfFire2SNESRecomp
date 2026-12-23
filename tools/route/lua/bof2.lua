-- Breath of Fire II (USA) route helpers for the snesrecomp Lua bridge (docs/LUA_TCP.md).
-- Loaded once with `eval`; segments are `run` scripts that call these. Every wait is on game memory with
-- a frame cap; a cap or a failed check raises an error, which the driver reports as FAIL.
-- What each address means, and how it was checked: tools/route/README.md

A_MAP     = 0x0C99   -- 16-bit map id
A_X, A_Y  = 0x0E50, 0x0E51   -- leader's tile
A_MODE    = 0x0C80   -- 2 field, 4 text box, 6 menu, 8 battle, 0 loading
A_SUB     = 0x0C81
A_REQ     = 0x0C86   -- pending change of state; 4 = battle, 2 = text, 3/5 = menu
A_FACE    = 0x12E0   -- 0 up, 1 right, 2 down, 3 left
A_STEPS   = 0x12DC   -- steps since the last battle
A_TASK    = 0x0046   -- program of task 0: 10 = the field program
A_ZENNY   = 0x504A
A_OCC_POS, A_OCC = 0x1D78, 0x1DAC   -- tiles taken by people and things: 26 x,y pairs; flag bit 7 = in use
FIRST_PERSON, PEOPLE = 14, 0x1400   -- slots below 14 are things (grass, doors); people are 0x40-byte objects

function rd8(a) return mainmemory.read_u8(a) end
function rd16(a) return mainmemory.read_u16_le(a) end
function rom8(o) memory.usememorydomain("CARTROM") local v = memory.read_u8(o) memory.usememorydomain("WRAM") return v end
function rom16(o) return rom8(o) + 256 * rom8(o + 1) end
function map() return rd16(A_MAP) end
function pos() return rd8(A_X), rd8(A_Y) end
function mode() return rd8(A_MODE) end
function zenny() return rd16(A_ZENNY) end
function in_battle() return mode() == 8 end
-- The name is the first field of a record; translations with their own code keep a longer one at its end.
function hero_is_ryu() local a = OWN_CODE and 0x521A or 0x51E0 return rd8(a) == 0x52 and rd8(a + 1) == 0x79 and rd8(a + 2) == 0x75 end
function free() return mode() == 2 and rd8(A_SUB) == 0 and rd8(A_REQ) == 0 and rd8(A_TASK) == 10 end
function diag()
  return string.format("map=%X mode=%02X.%02X req=%02X scene=%X pos=%d,%d zenny=%d frame=%d",
    map(), mode(), rd8(A_SUB), rd8(A_REQ), rd16(0x0D96), rd8(A_X), rd8(A_Y), zenny(), emu.framecount())
end

function fail(msg) error("FAIL " .. msg .. " [" .. diag() .. "]", 0) end
function check(what, ok, detail)
  if not ok then fail(what .. (detail and (": " .. detail) or "")) end
  print("PASS " .. what)
end
function frames(n) for _ = 1, n do emu.frameadvance() end end
function btn(b) local t = {} for k in string.gmatch(b, "[^+]+") do t[k] = true end return t end
-- hold for n frames, then let go for gap frames
function press(b, n, gap)
  local t = btn(b)
  for _ = 1, n or 3 do joypad.set(t, 1) emu.frameadvance() end
  frames(gap or 12)
end
function wait_until(cond, cap, what)
  for _ = 1, cap do if cond() then return end emu.frameadvance() end
  fail(what .. " (not reached in " .. cap .. " frames)")
end

-- ---- the map ------------------------------------------------------------------------------------------
-- Portal table: u16 offset per map, then [push-door count, doors][door count, doors][way out].
-- A door is x, y, destination x, y, u16 map*4+facing, flags. The way out has no x, y of its own: it is used
-- from every terrain-5 tile.
local PORTALS = 0x51800
function doors(m)
  local o, t = PORTALS + rom16(PORTALS + 2 * m), {}
  if m > 0x200 or rom8(o) >= 0x80 then return t end
  for _ = 1, 2 do
    local n = rom8(o) o = o + 1
    for _ = 1, n do
      t[#t + 1] = { x = rom8(o), y = rom8(o + 1), to = rom16(o + 4) // 4 }
      o = o + 7
    end
  end
  return t
end

-- Terrain of a tile, by the game's own lookup ($C1:133B): scene grid > 16x16 block > 2x2 block > tile > type.
local function far(dp, y)
  local p = (rd16(dp) | (rd8(dp + 2) << 16)) + y
  local bank = p >> 16
  if bank == 0x7E or bank == 0x7F then return rd8(p & 0x1FFFF) end
  return rom8(p & 0x3FFFFF)
end
local function layer(x, y, grid)
  local block = rd8(grid + (y & 0xF0) + ((x & 0xF0) >> 4))
  local quad = rd16(0x8000 + ((block << 6) + ((x & 14) >> 1) + ((y & 14) << 2)) * 2)
  local i = ((quad << 2) & 0x3FFF) + (x & 1) + ((y & 1) << 1)
  return far(0x86, (rd8(0xC000 + i) << 8) | far(0x80, i))
end
function terrain(x, y)
  local t = layer(x + rd16(0x0D8D), y + rd16(0x0D8F), 0xE000)
  local f = rd8(0x0D20)
  if t == 0 and f & 2 ~= 0 then
    if f & 4 ~= 0 then return 0 end
    t = layer(x + rd16(0x0D91), y + rd16(0x0D93), 0xE100)
  end
  return t
end
-- What the leader may step on (jump table $C3:2BB4). 4 is a door and 5 a way out: only as a goal.
local WALK = { [0] = true, [1] = true, [2] = true, [8] = true, [9] = true, [10] = true, [11] = true, [15] = true }
-- On the world map ($0C9D = 0) 8 and 9 are water and 11 is forest.
local function walkable(t)
  if rd8(0x0C9D) == 0 and t >= 8 and t <= 11 and t ~= 10 then return false end
  return t >= 0x10 or WALK[t] or false
end

local DIRS = { { "Up", 0, -1 }, { "Right", 1, 0 }, { "Down", 0, 1 }, { "Left", -1, 0 } }
-- Five free tiles to the right of x, y.
function open_right(x, y)
  for i = 1, 5 do local t = terrain(x + i, y) if t == 4 or t == 5 or not walkable(t) then return false end end
  return true
end
local function key(x, y) return y * 256 + x end
function occupied(first, last)
  local t = {}
  for i = first or 1, last or 25 do
    if rd8(A_OCC + i) >= 0x80 then t[key(rd8(A_OCC_POS + 2 * i), rd8(A_OCC_POS + 2 * i + 1))] = true end
  end
  return t
end

-- One step. True when the tile changed or the game took over.
function step(d)
  local x, y, m = rd8(A_X), rd8(A_Y), map()
  if no_encounters then mainmemory.write_u8(A_STEPS, 0) end   -- testtools.lua, encounters(false)
  local at
  for i = 1, 96 do                                      -- under water a step is slow: while he moves, wait
    if i % 24 == 1 then local now = rd16(0x1006) * 65536 + rd16(0x1009) if i > 1 and now == at then return false end at = now end
    joypad.set(btn(d), 1) emu.frameadvance()
    if rd8(A_X) ~= x or rd8(A_Y) ~= y or map() ~= m or not free() then
      for _ = 1, 3 do if not free() then break end emu.frameadvance() end
      return true
    end
  end
  return false
end

-- Turn towards something solid. Ryu turns only by walking, so step away and back. d: index in DIRS.
function face(d)
  frames(16)                                           -- buttons are ignored until the last step has finished
  if rd8(A_FACE) == d - 1 then return end
  step(DIRS[(d + 1) % 4 + 1][1]) frames(16)
  step(DIRS[d][1]) frames(16)
end

-- Walk to the nearest tile where want(x, y, terrain) is true. Returns "there", or "event" when the game took
-- over (text, a map change). Random battles are fought on the way. Things in the way (grass) are cut with A.
function walk(want, what)
  local m, seen_t, bad, cut, tries, reads = map(), {}, {}, false, 0, 0
  local function ter(k)
    if not seen_t[k] then
      seen_t[k] = terrain(k % 256, k // 256)
      reads = reads + 1
      if reads % 60 == 0 then emu.frameadvance() end
    end
    return seen_t[k]
  end
  for _ = 1, 900 do
    if in_battle() or rd8(A_REQ) == 4 then fight() end
    if map() ~= m or not free() then return "event" end
    local taken = occupied(cut and FIRST_PERSON or 1)
    local here = key(pos())
    if want(here % 256, here // 256, ter(here)) then return "there" end
    -- breadth first from where we stand; from[k] = the first move of the way there
    local from, q, h, first = { [here] = 0 }, { here }, 1, nil
    while h <= #q and not first do
      local k = q[h] h = h + 1
      for i = 1, 4 do
        local nx, ny = k % 256 + DIRS[i][2], k // 256 + DIRS[i][3]
        local nk = key(nx, ny)
        if nx >= 0 and nx < 256 and ny >= 0 and ny < 256 and from[nk] == nil
           and not bad[k * 4 + i] and not taken[nk] then
          local t = ter(nk)
          local goal = want(nx, ny, t)
          if goal or walkable(t) then
            from[nk] = from[k] == 0 and i or from[k]
            if goal then first = from[nk] break end
            q[#q + 1] = nk
          end
        end
      end
      if h % 200 == 0 then emu.frameadvance() end
    end
    if first then
      if not step(DIRS[first][1]) and free() then
        if cut then face(first) press("A", 3, 60) end  -- grass: A cuts it, but only when Ryu faces it
        tries = tries + 1
        if tries > 30 then fail("walk to " .. what .. ": stuck") end
        if tries % 2 == 0 then bad[here * 4 + first] = true end
      end
    elseif not cut then cut = true
    else
      tries = tries + 1
      if tries > 30 then fail("walk to " .. what .. ": no way there") end
      bad, cut = {}, false
      frames(60)
    end
  end
  fail("walk to " .. what .. ": too long")
end
function walk_to(x, y) return walk(function(a, b) return a == x and b == y end, x .. "," .. y) end

-- Walk onto a tile that changes the map, talking through any scene that starts on the way.
local function through(want, what)
  local m = map()
  for _ = 1, 12 do
    local r = walk(want, what)
    for _ = 1, r == "there" and 200 or 60 do if map() ~= m or mode() == 4 then break end emu.frameadvance() end
    if map() ~= m then
      wait_until(function() return free() or mode() == 4 end, 600, what .. ": new map")
      frames(20)
      return
    end
    talk_out()
  end
  fail(what .. ": still on the same map")
end
-- Through the door that leads to map `to`.
function go(to)
  for _, d in ipairs(doors(map())) do
    if d.to == to then
      through(function(x, y) return x == d.x and y == d.y end, string.format("door to %X", to))
      return
    end
  end
  fail(string.format("no door from %X to %X", map(), to))
end
-- Out by the nearest terrain-5 tile.
function leave() through(function(_, _, t) return t == 5 end, "the way out") end

-- ---- people, text, battle ------------------------------------------------------------------------------
function person(slot) local a = PEOPLE + 0x40 * slot return rd16(a + 6) // 16, rd16(a + 9) // 16 end
-- Press A through text until control has been back for `hold` frames; battles on the way are fought.
function talk_out(cap, hold)
  local quiet, f0 = 0, emu.framecount()
  while emu.framecount() - f0 < (cap or 6000) do
    if in_battle() then fight()
    elseif free() then
      quiet = quiet + 1
      if quiet > (hold or 60) then return end
      emu.frameadvance()
    else quiet = 0 press("A", 2, 12) end
  end
  fail("text did not end")
end
-- Go up to the person in `slot` and press A. True once a text box opens (or a scene starts on the way).
-- reach = 2 talks across a shop counter.
function talk(slot, reach)
  reach = reach or 1
  for _ = 1, 10 do
    local x, y = person(slot)
    local function beside(a, b) return (a == x and math.abs(b - y) == reach) or (b == y and math.abs(a - x) == reach) end
    if walk(beside, "person " .. slot) == "event" then return true end
    local px, py = pos()
    x, y = person(slot)
    for i = 1, 4 do
      if px + reach * DIRS[i][2] == x and py + reach * DIRS[i][3] == y then
        press(DIRS[i][1], 2, 0) press(DIRS[i][1] .. "+A", 4, 20)
        if not free() then return true end
      end
    end
  end
  fail("person " .. slot .. " does not answer")
end
-- Attack with everyone until the battle is over.
function fight(cap)
  wait_until(in_battle, 300, "battle start")
  local f0 = emu.framecount()
  while in_battle() do
    if emu.framecount() - f0 > (cap or 12000) then fail("battle did not end") end
    press("A", 3, 12)
  end
  battles = (battles or 0) + 1
  wait_until(function() return free() or mode() == 4 end, 600, "field after battle")
end
function who()
  for i = 1, 25 do if rd8(A_OCC + i) >= 0x80 then print("slot " .. i .. " at " .. rd8(A_OCC_POS + 2 * i) .. "," .. rd8(A_OCC_POS + 2 * i + 1)) end end
  for _, d in ipairs(doors(map())) do print(string.format("door %d,%d > %X", d.x, d.y, d.to)) end
end
-- Walk to a tile, talking through scenes on the way; stops early if a scene moves us to another map.
function travel(x, y)
  local m = map()
  for _ = 1, 12 do
    if walk_to(x, y) == "there" then return end
    for _ = 1, 60 do if map() ~= m then return end emu.frameadvance() end
    talk_out()
    if map() ~= m then return end
  end
  fail("travel to " .. x .. "," .. y)
end
-- From map 4C (late45) onto the world map in front of the rain cave: the door's destination is changed while it loads.
function to_world()
  local wx, wy
  for _, d in ipairs(doors(0)) do if d.to == 0x20 then wx, wy = d.x, d.y + 1 end end
  walk(function(x, y) return x == 19 and y == 31 end, "door")
  while map() == 0x4C do joypad.set({ Down = true }, 1) emu.frameadvance() end
  mainmemory.write_u16_le(0x5030, 0) mainmemory.write_u16_le(A_MAP, 0)
  wait_until(free, 600, "world map")
  for k = 0, 4 do
    local a = k < 4 and 0x1000 + 0xA0 * k or 0x12C0
    mainmemory.write_u16_le(a + 6, wx * 16 + 8) mainmemory.write_u16_le(a + 9, wy * 16 + 12)
    mainmemory.write_u8(a + 0xB, wx) mainmemory.write_u8(a + 0xC, wy)
  end
  frames(100) press("X", 4, 200) press("B", 4, 60) wait_until(free, 600, "field") frames(70)
  check("on the world map", map() == 0 and rd8(A_X) == wx and rd8(A_Y) == wy)
end
