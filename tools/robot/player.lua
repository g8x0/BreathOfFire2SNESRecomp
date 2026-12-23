-- The robot player. Loaded after tools/route/lua/bof2.lua and testtools.lua, whose walk, fight and talk_out it replaces.
-- It plays with the pad only and knows where it is from the game's memory. What it learns goes to the driver (robot.py)
-- as "MEM" lines and comes back in MEMORY at the next start. README.md tells the rest.
MEMORY = MEMORY or {}
ATLAS = ATLAS or {}                                    -- "map.arrival": the doors one can walk to from there (survey.lua)
local DIRS = { { "Up", 0, -1 }, { "Right", 1, 0 }, { "Down", 0, 1 }, { "Left", -1, 0 } }
local LIVE, LSIZE, FOE, FSIZE, REC = 0x1000, 0xA0, 0x1400, 0x80, 0x40
local BAG, SPELLS = 0x5060, 0x5420
local function key(x, y) return y * 256 + x end
local function remember(k, v) if MEMORY[k] ~= v then MEMORY[k] = v print("MEM " .. k .. " " .. tostring(v)) end end
careful = 0                                             -- raised after a lost battle: heals earlier, uses its best spells
THINKING = 0                                            -- when the robot last looked for a way: a still picture then means nothing (watch.lua)
note = function(s) history[#history + 1] = emu.framecount() .. " " .. s if #history > 60 then table.remove(history, 1) end end
history = {}

-- ---- what the cursor is on -------------------------------------------------------------------------------------------
local function lit_cell(x, y) local w = rd16(0x2000 + 2 * (y * 32 + x)) local p = (w >> 10) & 7 return (p == 1 or p == 4) and w & 0x3FF ~= 0 end
function lits()
  local seen, t = {}, {}
  for y = 0, 27 do for x = 0, 31 do
    if not seen[key(x, y)] and lit_cell(x, y) then
      local w, h = 1, 1
      while x + w < 32 and lit_cell(x + w, y) do w = w + 1 end
      while y + h < 28 and lit_cell(x, y + h) do h = h + 1 end
      for j = 0, h - 1 do for i = 0, w - 1 do seen[key(x + i, y + j)] = true end end
      t[#t + 1] = { x = x, y = y, w = w, h = h }
    end
  end end
  return t
end
local function lit(test) for _, b in ipairs(lits()) do if test(b) then return b end end end
local function wait_lit(test, cap) for _ = 1, cap or 60 do local b = lit(test) if b then return b end emu.frameadvance() end end
-- Press until the lit box that passes `test` stands at x, y. nil for a coordinate that does not matter.
local function aim(test, x, y, tries)
  for _ = 1, tries or 24 do
    local b = wait_lit(test, 30)
    if not b then return false end
    if (not y or b.y == y) and (not x or b.x == x) then return true end
    press(y and b.y < y and "Down" or y and b.y > y and "Up" or b.x < x and "Right" or "Left", 2, 6)
  end
  return false
end

-- ---- party and enemies -----------------------------------------------------------------------------------------------
local SPELL = {}                                       -- effect tables from the ROM: cost, element, who, how many
local function spell(id)
  if not SPELL[id] then
    local a = 0x584F0 + 16 * id
    SPELL[id] = { id = id, cost = rom16(a + 8), friend = rom8(a + 11) == 0x8A, element = rom8(a + 12), all = rom8(a + 13) & 0x20 ~= 0 }
  end
  return SPELL[id]
end
local CURES = { [0x03] = 30, [0x2F] = 60, [0x01] = 60, [0x0B] = 120, [0x0C] = 999 }   -- least that they give back
local HERBS = { [0x01] = 40, [0x02] = 200, [0x03] = 100, [0x04] = 999 }
local ATTACKS = { [0x02] = 1, [0x05] = 1, [0x07] = 1, [0x0A] = 1, [0x21] = 1, [0x22] = 1, [0x23] = 1, [0x24] = 1, [0x25] = 1, [0x26] = 1, [0x27] = 1,
                  [0x28] = 1, [0x29] = 1, [0x2A] = 1, [0x2B] = 1 }
function members()
  local t = {}
  for i = 0, 3 do
    local a = LIVE + LSIZE * i
    if rd8(a) ~= 0 and rd8(0x5050 + i) ~= 0xFF then
      local r = a + REC
      t[#t + 1] = { i = i, id = rd8(r + 6), level = rd8(r + 7), hp = rd16(r + 8), max = rd16(r + 0xA), ap = rd16(r + 0xC), apmax = rd16(r + 0xE), status = rd8(r + 5), atk = rd16(r + 0x22) }
    end
  end
  return t
end
function foes()
  local t = {}
  for i = 0, 5 do
    local a = FOE + FSIZE * i
    if rd8(a) ~= 0 and rd16(a + 0x48) > 0 then
      local n = "" for k = 0, 7 do local c = rd8(a + REC + k) if c < 32 or c > 126 then break end n = n .. string.char(c) end
      t[#t + 1] = { i = i, hp = rd16(a + 0x48), max = rd16(a + 0x4A), def = rd16(a + 0x64), name = n }
    end
  end
  return t
end
local function spells_of(id) local t = {} for k = 0, 31 do local s = rd8(SPELLS + 32 * id + k) if s ~= 0 then t[#t + 1] = { at = #t, id = s } end end return t end
function bag_slot(id) for k = 0, 39 do if rd8(BAG + 2 * k) == id and rd8(BAG + 2 * k + 1) > 0 then return k end end end
function count(id) local n = 0 for k = 0, 39 do if rd8(BAG + 2 * k) == id then n = n + rd8(BAG + 2 * k + 1) end end return n end

-- ---- battle ----------------------------------------------------------------------------------------------------------
local ASKS, SCREEN = 0x0F01, 0x0F02                    -- 6 while a command is chosen; 2 commands, 8 a target, 10 spells, 18 items
local function asking() return rd8(ASKS) == 6 and rd8(SCREEN) == 2 end
local function command(b) return b.y >= 20 and (b.x >= 18 and b.x <= 21 and b.w >= 3 or (b.x == 16 or b.x == 23 or b.x == 26) and b.h > 2) end   -- 26, and names at 1: Ryusui's windows
local function list_box(b) return b.y >= 20 and b.w >= 4 and b.x < 24 end
local function actor() local b = wait_lit(function(q) return (q.x == 3 and q.w <= 5 or q.x == 1 and q.w <= 7) and q.y >= 20 end, 40) return b and (b.y - 20) // 2 end
local function to_command(row)                         -- 0 attack, 1 own skill, 2 spell, 3 item
  for _ = 1, 8 do
    local b = wait_lit(command, 40)
    if not b then return false end
    if b.x == 16 then press("Right", 2, 6) elseif b.x >= 23 then press("Left", 2, 6)
    else return aim(command, nil, 20 + 2 * row) end
  end
  return false
end
local function run_away()                              -- the right column of the commands
  for _ = 1, 8 do
    local b = wait_lit(command, 40)
    if not b then return false end
    if b.x >= 23 then press("A", 2, 20) note("runs") return true end
    press("Right", 2, 8)
  end
end
local function defend()                                -- R on the commands
  if not wait_lit(command, 40) then return false end
  press("R", 2, 12)
  press("A", 2, 12)
  return true
end
local function back() for _ = 1, 6 do if asking() then return end press("B", 2, 12) end end
local function pick_in_list(at, seen)                  -- two columns, or one of long names; the list scrolls, so go by moves, and check with `seen`
  for _ = 1, 60 do
    if seen() then return true end
    local b = lit(list_box)
    if not b then return false end
    local col = b.x >= 12 and 1 or 0
    if b.x == 2 then press("Down", 2, 5)
    elseif col ~= at % 2 then press(col == 0 and "Right" or "Left", 2, 5)
    else press("Down", 2, 5) end
  end
  return false
end
local function at_foe(n)                               -- names stand three to a row in the order of the fighters
  for _ = 1, 8 do
    local b = lit(list_box)
    if not b then break end
    local col, row = b.x >= 21 and 2 or b.x >= 12 and 1 or 0, b.y >= 24 and 1 or 0
    if col + 3 * row == n then break end
    press(col + 3 * row < n and "Right" or "Left", 2, 6)  -- to the next one who stands, also in the row below; Down can end at the party
  end
end
local function attack(n) if not to_command(0) then return false end press("A", 2, 10) at_foe(n) press("A", 2, 10) return true end
local function cast(m, s, target)
  if not to_command(2) then return false end
  press("A", 2, 14)
  if rd8(SCREEN) ~= 10 then return false end
  if not pick_in_list(s.at, function() return rd8(0x0F43) == s.id end) then back() return false end
  press("A", 2, 12)
  if not asking() and rd8(ASKS) == 6 then
    if spell(s.id).friend then aim(list_box, nil, 20 + 2 * (target or 0), 8) else at_foe(target or 0) end
    press("A", 2, 12)
  end
  if rd8(ASKS) == 6 and rd8(SCREEN) ~= 2 then back() return false end
  note(string.format("%d casts %02X", m.id, s.id))
  return true
end
local function use_item(k, target)
  if not to_command(3) then return false end
  press("A", 2, 14)
  if rd8(SCREEN) ~= 18 then return false end
  if not pick_in_list(k, function() return rd8(0x0F43) == rd8(BAG + 2 * k) and rd8(0x0F0E) == 2 * k end) then back() return false end   -- $0F0E: the place in the bag, twice
  press("A", 2, 12)
  aim(list_box, nil, 20 + 2 * target, 8)
  press("A", 2, 12)
  if rd8(ASKS) == 6 and rd8(SCREEN) ~= 2 then back() return false end
  note("item " .. rd8(BAG + 2 * k))
  return true
end

local planned                                          -- healing already ordered this round, per member
-- A battle with a trick to it: PLAN(m, party, foe, do) gives member m's order and returns true, or returns nothing for the usual one.
-- do.spell(id, target), do.item(id, target), do.defend(), do.knows(id).
PLAN = nil
local function decide(m, party, foe, boss)
  local spells, most = spells_of(m.id), 0
  if PLAN then
    local function known(id) for _, s in ipairs(spells) do if s.id == id then return s end end end
    if PLAN(m, party, foe, {
      spell = function(id, target) local s = known(id) return s and spell(id).cost <= m.ap and cast(m, s, target or 0) end,
      item = function(id, target) local k = bag_slot(id) return k and k < 20 and use_item(k, target or 0) end,
      defend = defend, knows = known }) then return "plan" end
  end
  -- 0. an even fight is no fight: alone against several, or half dead without herbs, is a reason to run
  if not boss and planned.runs ~= false and (runs or 0) < 4 then
    local hp, max, up = 0, 0, 0
    for _, p in ipairs(party) do hp, max = hp + p.hp, max + p.max if p.hp > 0 then up = up + 1 end end
    if (up == 1 and #foe >= 2 and m.level < 25) or (hp < 0.35 * max and count(1) + count(2) + count(3) == 0) then
      runs = (runs or 0) + 1
      if run_away() then return "run" end
    end
  end
  for _, f in ipairs(foe) do most = most + f.hp end
  -- 1. somebody is low
  local limit = (boss and 0.55 or 0.4) + 0.1 * careful
  local low, worst = 0, nil
  for _, p in ipairs(party) do
    local hp = p.hp > 0 and p.hp + (planned[p.i] or 0) or p.max
    if p.hp > 0 and hp < limit * p.max then low = low + 1 if not worst or hp / p.max < worst.r then worst = { p = p, r = hp / p.max } end end
  end
  if worst then
    local best
    for _, s in ipairs(spells) do
      local d = CURES[s.id]
      if d and spell(s.id).cost <= m.ap and (not best or (low > 1 and spell(s.id).all and not spell(best.id).all) or (d > CURES[best.id] and CURES[best.id] < worst.p.max - worst.p.hp)) then best = s end
    end
    if best and cast(m, best, worst.p.i) then
      for _, p in ipairs(party) do if p == worst.p or spell(best.id).all then planned[p.i] = (planned[p.i] or 0) + CURES[best.id] end end
      return "cure"
    end
    for _, id in ipairs(boss and { 0x02, 0x03, 0x01, 0x04 } or { 0x01, 0x03, 0x02 }) do
      local k = bag_slot(id)
      if k and k < 20 and use_item(k, worst.p.i) then planned[worst.p.i] = (planned[worst.p.i] or 0) + HERBS[id] return "herb" end
    end
  end
  -- 2. somebody is down, in a battle that is worth it
  if boss then for _, p in ipairs(party) do if p.hp == 0 and not planned["up" .. p.i] then
    for _, s in ipairs(spells) do if (s.id == 0x0E or s.id == 0x0F) and spell(s.id).cost <= m.ap and cast(m, s, p.i) then planned["up" .. p.i] = 1 return "raise" end end
    local k = bag_slot(0x05)
    if k and k < 20 and use_item(k, p.i) then planned["up" .. p.i] = 1 return "raise" end
  end end end
  -- 3. the enemy to go for: the one nearest its end
  local n, target = 0, 0
  for i, f in ipairs(foe) do if not n or i == 1 or f.hp < foe[n].hp then n, target = i, f.i end end      -- a fallen one leaves its place in the list empty
  -- 4. dragons and attack spells: in a boss battle always, in others while there is plenty of AP
  if boss and m.id == 0 and m.ap >= 0.8 * m.apmax and most > 150 then
    for k = #spells, 1, -1 do local s = spells[k] if s.id >= 0x30 and s.id <= 0x37 and cast(m, s, target) then return "dragon" end end
  end
  if (boss and most > 3 * m.atk) or (m.ap > 0.6 * m.apmax and #foe >= 3) then
    local best, value
    for _, s in ipairs(spells) do
      local q = spell(s.id)
      if ATTACKS[s.id] and q.cost <= m.ap and q.cost > 0 then
        local v = MEMORY["dmg." .. foe[n].name .. "." .. s.id] or 8 * q.cost
        v = v * (q.all and #foe or 1)
        if not best or v > value then best, value = s, v end
      end
    end
    local plain = MEMORY["dmg." .. foe[n].name .. ".atk" .. m.id] or math.max(1, m.atk - foe[n].def // 2)
    if best and value > plain and cast(m, best, target) then return "spell " .. best.id end
  end
  attack(target)
  return "attack"
end

-- Start a battle of the story, 1 to 71 ($0CA7), right here: practice against any boss.
function boss_battle(n, bg)
  frames(16)
  mainmemory.write_u8(0x0CA7, n)
  mainmemory.write_u16_le(0x0CA8, bg or 0x2FE)
  mainmemory.write_u8(A_STEPS, 0)
  mainmemory.write_u8(A_REQ, 4)
  for _ = 1, 600 do if in_battle() then return true end emu.frameadvance() end
  return false
end
lost = 0
function fight(cap)
  wait_until(function() return in_battle() or free() end, 400, "battle start")
  if not in_battle() then return end
  local f0, rounds, boss, first, said = emu.framecount(), 0, false, nil, 0
  local start = emu.framecount()
  local last_change, sum0 = emu.framecount(), -1
  planned, runs = {}, 0
  local down = false
  while in_battle() do
    local now = emu.framecount()
    if now - f0 > (cap or 60000) then fail("battle did not end") end
    local party, foe = members(), foes()
    local sum = 0 for _, f in ipairs(foe) do sum = sum + f.hp end for _, p in ipairs(party) do sum = sum + 7 * p.hp + p.ap end
    if sum ~= sum0 then sum0, last_change = sum, now end
    if now - last_change > 12000 then fail("battle stands still") end
    if not first and #foe > 0 and asking() then
      first = {} for _, f in ipairs(foe) do first[#first + 1] = f.name .. "/" .. f.max end
      local top, lv = 0, 1
      for _, f in ipairs(foe) do top = math.max(top, f.max) end
      for _, p in ipairs(party) do lv = math.max(lv, p.level) end
      boss = top >= 60 + 12 * lv
      note((boss and "BOSS " or "battle ") .. table.concat(first, " "))
      if boss then print("BOSS " .. table.concat(first, " ") .. " " .. diag()) end
    end
    local alive = false for _, p in ipairs(party) do alive = alive or p.hp > 0 end
    if not alive and #party > 0 and not down then down = true lost = lost + 1 note("party down") end
    if asking() and #foe > 0 then
      local who = actor()
      local m for _, p in ipairs(party) do if p.i == who then m = p end end
      if who == 0 or not said or said > (who or 0) then planned = {} rounds = rounds + 1 end
      said = who or 0
      if m and asking() then decide(m, party, foe, boss) else press("A", 2, 10) end
    elseif rd8(ASKS) == 6 and rd8(0x0F00) == 2 then press("B", 2, 12)
    else press("A", 2, 8) end
  end
  battles = (battles or 0) + 1
  if boss then print(string.format("BOSS done, %d rounds, %d frames", rounds, emu.framecount() - start)) end
  wait_until(function() return free() or mode() == 4 or mode() == 2 end, 1500, "field after battle")
end

-- ---- healing between battles, through the field menu -------------------------------------------------------------------
local function menu_open()
  for _ = 1, 4 do
    press("X", 3, 40)
    for _ = 1, 120 do if rd16(0x0D96) == 0x263 and lit(function(b) return b.x <= 2 end) then frames(24) return true end emu.frameadvance() end
  end
  return false
end
local function menu_close() for _ = 1, 14 do if free() then return true end press("B", 3, 24) end return free() end
-- Use an item on a member. True when it was used up.
function use(id, who)
  local k = bag_slot(id)
  if not k or not free() or not menu_open() then menu_close() return false end
  local have = count(id)
  local function cell(b) return b.x >= 9 and b.y > 4 end
  for _ = 1, 6 do press("A", 3, 10) if wait_lit(function(b) return b.x <= 2 and b.y >= 16 end, 40) then break end end   -- Items
  aim(function(b) return b.x <= 2 and b.y >= 16 end, nil, 16)
  press("A", 3, 30)                                      -- Use
  if wait_lit(cell, 60) then
    frames(12)
    if lit(function(b) return b.x > 10 and b.x < 16 and b.y == 6 end) then for _ = 1, k do press("Down", 3, 10) end   -- one column
    elseif k < 20 then                                       -- the rows that are on the screen
      if aim(cell, nil, 6 + 2 * (k // 2)) and k % 2 == 1 then press("Right", 3, 10) end
    else for _ = 1, k // 2 do press("Down", 3, 10) end if k % 2 == 1 then press("Right", 3, 10) end end
    press("A", 3, 30)
    local row = who                                      -- the names stand in the order of the records, whoever leads
    for i = 0, 3 do if rd8(0x51E6 + 64 * i) == rd8(0x5050 + who) then row = i end end
    aim(cell, nil, 6 + 5 * row, 6)
    press("A", 3, 40)
  end
  menu_close()
  return count(id) < have
end
function heal_up(limit)
  limit = limit or 0.6
  for _ = 1, 12 do
    if not free() then return end
    local w for _, p in ipairs(members()) do if p.hp > 0 and p.hp < limit * p.max and (not w or p.hp / p.max < w.hp / w.max) then w = p end end
    if not w then return end
    local id for _, h in ipairs{ 0x01, 0x03, 0x02 } do if count(h) > 0 and (h == 0x01 or w.max - w.hp > 80) then id = h break end end
    id = id or (count(0x02) > 3 and 0x02)
    if not id then note("no herbs left") return end
    if not use(id, w.i) then note("healing did not work") return end
  end
end

-- ---- walking ---------------------------------------------------------------------------------------------------------
-- Like bof2.lua's walk, but it plans the whole way once and follows it, plans again only when something is in the way,
-- fights with the brain above and heals afterwards. want(x, y, terrain) says where to. Returns "there", "event" when
-- the game took over, or nil and why it gave up.
local SOLID = {}
function at_sea() return rd8(0x0C9D) == 0 and rd8(0x12C1) == 0x1C end      -- on the whale
local WORLD, SEA, WOOD                                 -- how we travel; WOOD: Spar in front walks through thick wood
local function can(t)
  if WORLD then
    if SEA then return t == 8 or t == 9 end
    if t == 11 then return WOOD end
    if t == 8 or t == 9 then return false end
  end
  if (t == 1 or t == 2) and map() == 0x181 then return false end
  return t >= 0x10 or t <= 2 or (t >= 8 and t <= 11) or t == 13 or t == 15   -- 13: a ladder
end
-- The ground is read once per map and again after half a minute, since switches and bridges change it.
local GROUND, G_MAP, G_TIME = {}, -1, 0
function forget_ground() G_MAP = -1 end
local function ground(x, y)
  local k = key(x, y)
  local v = GROUND[k]
  if v then return v, false end
  v = terrain(x, y)
  GROUND[k] = v
  return v, true
end
local function fresh_ground()
  local m, f = map(), emu.framecount()
  WORLD, SEA, WOOD = rd8(0x0C9D) == 0, at_sea(), rd8(0x100D) == 7
  if m ~= G_MAP or (m ~= 0 and f - G_TIME > 1800) or f < G_TIME then GROUND, G_MAP, G_TIME = {}, m, f end
end
-- Lifts, currents and slides carry him while the game says he may walk: wait until he stands still. True when he was carried.
function settle()
  local moved = false
  for _ = 1, 100 do
    local a, x, y = map(), rd16(0x1006), rd16(0x1009)
    frames(14)
    if map() == a and rd16(0x1006) == x and rd16(0x1009) == y then return moved end
    moved = true
  end
  return moved
end
function can_stand(t) return can(t) and t ~= 4 and t ~= 5 end
-- Ten maps have ground at three heights that crosses itself ($C3:3053): 0 is the top, 0x10 the middle, 0x11 the bottom, and one
-- changes only over a tile 0x12. There the way is looked for with the height as part of the place.
local HEIGHT = { [0] = 2, [0x10] = 1, [0x11] = 0 }
local function heights(m) return m <= 0x26C and rom8(0xAC2E + m) >= 0x80 end
local function flood3(want, taken, bad, sx, sy)
  local up = HEIGHT[terrain(sx, sy)] or rd8(0x12D0)
  local here = key(sx, sy) + 65536 * up
  local from, prev, q, h, n, seen = { [here] = 0 }, {}, { here }, 1, 0, { [key(sx, sy)] = 0 }
  while h <= #q do
    local s = q[h] h = h + 1
    local k, level = s & 0xFFFF, s >> 16
    local x, y = k % 256, k // 256
    local on = ground(x, y)
    n = n + 0.2
    if n >= 40 then n = 0 THINKING = emu.framecount() emu.frameadvance() end
    for i = 1, 4 do
      local nx, ny = x + DIRS[i][2], y + DIRS[i][3]
      local nk = key(nx, ny)
      if nx >= 0 and nx < 256 and ny >= 0 and ny < 256 and not (bad and bad[k * 4 + i]) and not (taken and taken[nk]) then
        local t, read = ground(nx, ny)
        if read then n = n + 1 end
        local to = HEIGHT[t]
        local ok = can(t) and on + t ~= 3 and (not to or to == level or on == 0x12)
        local ns = nk + 65536 * (to or level)
        local goal = want(nx, ny, t) and (ok or not can(t))
        if (goal or ok) and from[ns] == nil then
          from[ns], prev[ns] = i, s
          seen[nk] = seen[nk] or i
          if goal then
            local way = {}
            while ns ~= here do table.insert(way, 1, from[ns]) ns = prev[ns] end
            return way
          end
          q[#q + 1] = ns
        end
      end
    end
  end
  return nil, seen
end
function flood(want, taken, bad, sx, sy)               -- shortest way: list of directions, or nil and what was reached
  fresh_ground()
  if not sx then sx, sy = pos() end
  if heights(map()) then return flood3(want, taken, bad, sx, sy) end
  local here = key(sx, sy)
  local from, q, h = { [here] = 0 }, { here }, 1
  local n, may = 0, {}                                 -- may: which ground carries us, asked once per kind
  while h <= #q do
    local k = q[h] h = h + 1
    local x, y = k % 256, k // 256
    local on = ground(x, y)                            -- 1 and 2 are the two sides of a ledge: no step from one to the other ($C3:2C1F)
    n = n + 0.25
    if n >= 40 then n = 0 THINKING = emu.framecount() emu.frameadvance() end
    for i = 1, 4 do
      local nx, ny = x + DIRS[i][2], y + DIRS[i][3]
      local nk = key(nx, ny)
      if nx >= 0 and nx < 256 and ny >= 0 and ny < 256 and from[nk] == nil and not (bad and bad[k * 4 + i]) and not (taken and taken[nk]) then
        local t, read = ground(nx, ny)
        if read then n = n + 1 end
        local goal = want(nx, ny, t)
        if may[t] == nil then may[t] = can(t) end
        if (goal or may[t]) and on + t ~= 3 then
          from[nk] = i
          if goal then
            local way = {}
            while nk ~= here do local d = from[nk] table.insert(way, 1, d) nk = nk - DIRS[d][2] - 256 * DIRS[d][3] end
            return way
          end
          q[#q + 1] = nk
        end
      end
    end
  end
  return nil, from
end
function walk(want, what)
  local m, bad, tries, cut = map(), {}, 0, false
  for _ = 1, 60 do
    if in_battle() or rd8(A_REQ) == 4 then fight() if not free() then return "event" end heal_up() end
    if map() ~= m or not free() then return "event" end
    local x, y = pos()
    if want(x, y, terrain(x, y)) then return "there" end
    local way = flood(want, occupied(cut and FIRST_PERSON or 1), bad)
    if map() ~= m or not free() then return in_battle() and walk(want, what) or "event" end
    if way then
      local left = #way
      for _, d in ipairs(way) do
        local before = key(pos())
        if not step(DIRS[d][1]) then
          if free() then
            if settle() then note("carried") return "event" end
            if cut then face(d) press("A", 3, 60) end
            tries = tries + 1
            if tries % 2 == 0 then bad[before * 4 + d] = true end
          end
          break
        end
        if in_battle() or rd8(A_REQ) == 4 or map() ~= m or not free() then break end
        if key(pos()) ~= before + DIRS[d][2] + 256 * DIRS[d][3] then            -- pushed, or a lift took him
          if settle() then note("carried") return "event" end
          break
        end
        left = left - 1
      end
      if left == 0 and map() == m and free() then          -- at the goal; a lift takes him away from it
        local x1, y1 = pos()
        frames(12)
        local x2, y2 = pos()
        if map() == m and free() and math.abs(x1 - x2) + math.abs(y1 - y2) > 0 then settle() note("carried") return "event" end
      end
    elseif not settle() then
      if cut then
        forget_ground()
        tries = tries + 9
        bad = {}
        frames(40)
      end
      cut = not cut
    end
    if tries > 24 then return nil, "no way to " .. what end
  end
  return nil, "too long on the way to " .. what
end

-- ---- text ------------------------------------------------------------------------------------------------------------
-- A through text; B out of menus. A choice takes the next number from ANSWERS (say(2, 1) before talking: the second, then
-- the first; numbered left to right, then down), else the first; the same question a third time gets another answer.
ANSWERS = {}
function say(...) ANSWERS = { ... } end
function choice() if mode() == 4 and rd8(0x1C80) == 0x0C then return lit(function(b) return b.x >= 2 and b.x < 28 and b.y >= 17 and b.y < 26 and b.h == 2 end) end end
function said() return game.command("said", "") end      -- "number text" of the last page of dialogue
local function answer(asked)
  local b = choice()
  local q = string.format("%X:%X.%X", map(), rd16(0x1C82), rd8(0x1C84))
  asked[q] = (asked[q] or 0) + 1
  local text = string.gsub(said(), "^%d+ ", "")
  local pick = table.remove(ANSWERS, 1) or (asked[q] > 2 and (asked[q] - 1) % 3 + 1) or 1
  if pick % 2 == 0 then press("Right", 3, 8) end
  for _ = 1, (pick - 1) // 2 do press("Down", 3, 8) end
  note(string.format("question %s: answer %d", q, pick))
  print(string.format("CHOICE %s took %d: %s", q, pick, text))
  press("A", 3, 20)
end
-- The list where one puts the party together; the hero is always in. It also comes up when somebody joins: PARTY = { names }
-- says who should go then, else they stay as they are.
PARTY = nil
function members_list() return mode() == 6 and rd8(A_SUB) == 4 and lit(function(b) return b.x == 5 and b.y >= 9 and b.y % 2 == 1 end) end
function pick_members(want)
  local list, order, n = {}, {}, 0                     -- everyone who has joined, in the order of the records: the hero need not be the first
  for i = 0, 8 do local id = rd8(0x51E6 + 64 * i) if id <= 8 and joined(id) then list[id] = n order[#order + 1] = id n = n + 1 end end
  local go, left = { [0] = true }, 3
  local function pick(id)
    if left == 0 or go[id] or not list[id] then return end
    go[id], left = true, left - 1
    aim(function(b) return b.x >= 3 and b.x <= 5 and b.y >= 9 end, nil, 9 + 2 * list[id]) press("A", 3, 50)
  end
  for _, w in ipairs(want or {}) do pick(IDS[w] or w) end
  if mode() == 6 then for _, id in ipairs(order) do pick(id) end end
  for _ = 1, 6 do if mode() ~= 6 then break end press("A", 3, 60) end
end
-- Hunting grounds ($0264, mode 0C) turn up on the world map. He is out of one when he steps over its edge, where there is a gap in the trees.
function leave_hunt()
  note("a hunting ground: out of it")
  local f0 = emu.framecount()
  while mode() == 0x0C and emu.framecount() - f0 < 1500 do
    local way = flood(function(x, y, t) return (y >= 32 or y <= 15) and can_stand(t) end)
    if not way then press("Down", 20, 4) end
    for _, d in ipairs(way or {}) do
      if mode() ~= 0x0C then break end
      local x, y = pos()
      for _ = 1, 40 do press(DIRS[d][1], 1, 0) local a, b = pos() if a ~= x or b ~= y or mode() ~= 0x0C then break end end
    end
    frames(20)
    if in_battle() then fight() end
  end
  print("SAY hunting ground: " .. (mode() == 0x0C and "still in it" or "left"))
  if mode() == 0x0C then savestate.save(OUT .. "hunt.sav") emu.frameadvance() fail("no way out of the hunting ground") end
end
function talk_out(cap, hold)
  local quiet, f0, presses, asked = 0, emu.framecount(), 0, {}
  while emu.framecount() - f0 < (cap or 20000) do
    if in_battle() then local s = emu.framecount() fight() quiet, f0 = 0, f0 + emu.framecount() - s   -- a long battle is no endless text
    elseif mode() == 0x0C and rd8(A_SUB) == 2 then leave_hunt() quiet = 0
    elseif free() then
      quiet = quiet + 1
      if quiet > (hold or 40) then return end
      emu.frameadvance()
    else
      quiet, presses = 0, presses + 1
      if members_list() then pick_members(PARTY)
      elseif mode() == 6 then press(presses % 10 == 9 and "A" or "B", 2, 20)
      elseif rd16(0x0D96) == 0x263 then press(presses % 12 == 11 and "A" or "B", 2, 20)   -- a shop or another list: out of it
      elseif choice() then answer(asked)
      elseif presses % 90 == 75 then press("B", 2, 12)
      elseif presses % 90 == 85 then press("Start", 2, 20)
      else press("A", 2, 10) end
    end
  end
  fail("text did not end")
end

-- ---- the story as the game keeps it -------------------------------------------------------------------------------------
STAGE = { 0x0C8C, 0x0C8D, 0x0C8E, 0x0C90 }
function S(n) return rd8(0x55C0 + (n >> 3)) & (1 << (n & 7)) ~= 0 end
function N(n) return rd8(0x55E0 + (n >> 3)) & (1 << (n & 7)) ~= 0 end
function chapter() return rd8(0x0C8C) end
function has_key(k) for i = 0, 15 do if rd8(0x50C0 + i) == k then return true end end return false end
function joined(id) for i = 0, 8 do local a = 0x51E0 + 64 * i if rd8(a + 6) == id then return rd8(a + 4) & 0x80 == 0 end end return false end
function story_mark()
  local t = {}
  for _, a in ipairs(STAGE) do t[#t + 1] = string.format("%X", rd8(a)) end
  for a = 0x55C0, 0x55FF do t[#t + 1] = string.format("%02X", rd8(a)) end
  for i = 0, 15 do t[#t + 1] = string.format("%02X", rd8(0x50C0 + i)) end
  for i = 0, 8 do t[#t + 1] = tostring(rd8(0x51E4 + 64 * i) >> 7) end
  return table.concat(t, ".")
end
function story_line()
  local s, n = {}, {}
  for i = 0, 0xFF do if S(i) then s[#s + 1] = string.format("%X", i) end if N(i) then n[#n + 1] = string.format("%X", i) end end
  return string.format("chapter %X stage %X step %X sub %X | S %s | N %s", rd8(0xC8C), rd8(0xC8D), rd8(0xC8E), rd8(0xC90), table.concat(s, " "), table.concat(n, " "))
end

-- What is new since the last call, in a few words.
local told = {}
function story_news()
  local t = {}
  local function put(k, v, s) if told[k] ~= v then if told[k] ~= nil then t[#t + 1] = s end told[k] = v end end
  for i, a in ipairs(STAGE) do put("s" .. i, rd8(a), ({ "chapter ", "stage ", "step ", "sub " })[i] .. string.format("%X", rd8(a))) end
  for i = 0, 0xFF do put("S" .. i, S(i), (S(i) and "+S" or "-S") .. string.format("%X", i)) put("N" .. i, N(i), (N(i) and "+N" or "-N") .. string.format("%X", i)) end
  for i = 0, 15 do local k = rd8(0x50C0 + i) if k ~= 0 then put("k" .. k, true, "") if not told["key" .. k] then told["key" .. k] = true t[#t + 1] = string.format("key item %X", k) end end end
  for i = 0, 8 do put("j" .. i, joined(i), string.format("%s %d", joined(i) and "joined" or "left", i)) end
  return table.concat(t, " ")
end

-- ---- from map to map ---------------------------------------------------------------------------------------------------
-- Every map's doors and its way out, from the ROM. to 0x2FF: the story decides.
function is_township(m) return m >= 5 and m <= 0xD and m ~= 7 end   -- 7 is Capitan
local LINKS, TOWN, OUT_OF_TOWN = {}, 0xA, false         -- the township map that he was on last: its houses lead back to it
local function town_house(m) return m == 0x9E or m == 0xAD or m == 0xD3 or m == 0xDC or m == 0xE5 or m == 0x112 end
function links(m)
  if is_township(map()) then TOWN, OUT_OF_TOWN = map(), false elseif map() < 5 then OUT_OF_TOWN = true end
  if LINKS[m] then                                     -- other towns use some of these rooms too: not a way from one town to the other
    if town_house(m) then for _, l in ipairs(LINKS[m]) do if l.out then l.to = OUT_OF_TOWN and 0x2FF or TOWN end end end
    return LINKS[m]
  end
  local t = {}
  if m <= 0x200 then
    local o = 0x51800 + rom16(0x51800 + 2 * m)
    if rom8(o) >= 0x80 then   -- one way out, to where one came from
      return m == map() and { { out = true, to = rd16(0x0C9B), tx = 0, ty = 0 } } or {}
    else
      for _ = 1, 2 do
        local n = rom8(o) o = o + 1
        for _ = 1, n do t[#t + 1] = { x = rom8(o), y = rom8(o + 1), to = rom16(o + 4) >> 2, tx = rom8(o + 2), ty = rom8(o + 3) } o = o + 7 end
      end
      if m ~= 0 then t[#t + 1] = { out = true, to = town_house(m) and not OUT_OF_TOWN and TOWN or m == 0x1B and 0 or rom16(o + 2) >> 2, tx = rom8(o), ty = rom8(o + 1) } end
      if m == 0 then for _, l in ipairs(t) do if l.to == 0x2FF and l.y > 170 then l.to, l.tx, l.ty = 0x1B, 46, 93 end end end   -- Evrai
    end
  end
  LINKS[m] = t
  emu.frameadvance()
  return t
end
-- A door the story decides on: the township (maps 5 to D as it grows) on the world map.
local function leads(m, l, target) return l.to == target or (target == 5 and is_township(l.to)) or (m == 0 and l.to == 0x2FF and is_township(target)) end
-- Which doors can be reached from here on foot: a set of indexes into links(map()).
function reachable(sx, sy)
  local _, from = flood(function() return false end, nil, nil, sx, sy)
  from = from or {}
  local t, list, door = {}, links(map()), {}
  local out
  for i, l in ipairs(list) do
    if l.out then out = i
    else
      door[key(l.x, l.y)] = true
      for d = 1, 4 do if from[key(l.x + DIRS[d][2], l.y + DIRS[d][3])] or from[key(l.x, l.y)] then t[i] = true end end
    end
  end
  if out then
    local n = 0
    local all = {}
    emu.frameadvance()
    for k in pairs(from) do all[#all + 1] = k if #all % 4000 == 0 then emu.frameadvance() end end
    for _, k in ipairs(all) do
      for d = 1, 4 do if ground(k % 256 + DIRS[d][2], k // 256 + DIRS[d][3]) == 5 and not door[k + DIRS[d][2] + 256 * DIRS[d][3]] then t[out] = true break end end
      n = n + 1
      if n % 9 == 0 then emu.frameadvance() end
      if t[out] then break end
    end
  end
  return t, from
end
local function door_at(m, x, y) for _, l in ipairs(links(m)) do if l.x == x and l.y == y then return true end end return false end
local function hit_open(l)                             -- a stuck door or fence: Katt breaks it (Y with her in front)
  local i = 0
  while i < 4 and rd8(0x5050 + i) ~= 3 do i = i + 1 end
  local x, y = pos()
  if i == 4 or not l.x or map() == 0 or math.abs(l.x - x) + math.abs(l.y - y) > 3 or not lead("Katt") then return end
  local dx, dy = l.x - x, l.y - y
  face(math.abs(dx) > math.abs(dy) and (dx > 0 and 2 or 4) or (dy > 0 and 3 or 1))
  press("Y", 4, 60) forget_ground()
end
function take(l)                                       -- use one link of the current map; true once on another map
  local m, waits = map(), 0
  for k = 0, 9 do
    local r, why
    ::again::
    if l.out then r, why = walk(function(x, y, q) return q == 5 and not door_at(m, x, y) end, "the way out")
    else r, why = walk(function(x, y) return x == l.x and y == l.y end, string.format("door %d,%d to %X", l.x, l.y, l.to)) end
    if not r and waits < 8 and free() and #people() > 0 then waits = waits + 1 frames(90) goto again end   -- somebody walks about in the way
    if not r then return false, why end
    for _ = 1, 90 do if map() ~= m or mode() == 4 or in_battle() then break end emu.frameadvance() end
    if map() ~= m then
      wait_until(function() return free() or mode() == 4 or mode() == 0x0C or in_battle() end, 1500, "new map") frames(16) forget_ground()
      if not free() then talk_out() end
      return true
    end
    if l.to == m and free() then local x, y = pos() if math.abs(x - l.tx) + math.abs(y - l.ty) <= 2 then return true end end   -- a door within the map
    if not free() then
      talk_out()
      if map() ~= m then return true end
      if k < 3 then hit_open(l) end
    elseif r == "there" and not l.out then
      local x, y = pos()
      if math.abs(x - l.x) + math.abs(y - l.y) > 2 then return true end   -- a door within the map
      press("Up", 6, 20)
    elseif r == "there" then press(DIRS[({ 3, 1, 4, 2 })[k % 4 + 1]][1], 14, 20)   -- we stood on it from the start: off and on
    end
  end
  return false, "the door does not open"
end
-- Travel to a map, over as many maps as it takes. Doors that turned out shut are remembered for this story state only.
TOWNSHIP = 5
local SHUT, SHUT_MARK = {}, nil                         -- doors that turned out shut, until the story moves
-- The door to take here for a map any number of maps away: its number in links(map()), or nil.
function route(target, bx, by, test)                    -- bx, by: from there instead (on this map); test(map, arrival): a place that will do
  if story_mark() ~= SHUT_MARK then SHUT, SHUT_MARK = {}, story_mark() end
  local here = map()
  local open = reachable(bx, by)
  emu.frameadvance()
  -- breadth first over places (a map and where one arrives on it): a map can be in pieces that only meet through others; ATLAS knows
  local from, q, h, first = {}, {}, 1, nil
  local function look_at(m, i, l, move)
    if (l.to >= 0x200 and m ~= 0) or SHUT[m .. "." .. i] then return end
    if leads(m, l, target) then first = first or move or i return end
    local k = l.to .. "." .. (l.ty * 256 + l.tx)
    if test and test(l.to, k) then first = first or move or i return end
    if from[k] or l.to >= 0x200 then return end
    from[k] = move or i
    q[#q + 1] = { l.to, k }
  end
  for i, l in ipairs(links(here)) do if open[i] then look_at(here, i, l) end if i % 30 == 0 then emu.frameadvance() end end
  while h <= #q and not first do
    local m, k = q[h][1], q[h][2]
    h = h + 1
    local may = ATLAS[k]
    for i, l in ipairs(links(m)) do if not may or may[i] then look_at(m, i, l, from[k]) end if i % 30 == 0 then emu.frameadvance() end end
    if h % 3 == 0 or m == 0 then emu.frameadvance() end
  end
  return first
end
local function arrived(target) return map() == target or (target == TOWNSHIP and is_township(map())) end
-- The 14 beaches where the whale comes (key item 0C, A on the sand); it swims from one to the other.
BEACHES = {}
local SANDY, S_WOOD                                    -- the world map's doors that can be reached from a beach
function swim(x, y, door)                              -- to the beach at x, y, or through a door (a link) on the water
  if #BEACHES == 0 then for i = 0, 13 do BEACHES[i + 1] = { rom8(0x19C85 + 2 * i), rom8(0x19C86 + 2 * i) } end end
  if not at_sea() then
    if not SANDY or S_WOOD ~= (rd8(0x100D) == 7) then
      SANDY, S_WOOD = {}, rd8(0x100D) == 7
      for _, q in ipairs(BEACHES) do emu.frameadvance() for i in pairs(reachable(q[1], q[2])) do SANDY[i] = true end end
    end
    local all = {}
    for _, q in ipairs(BEACHES) do all[key(q[1], q[2])] = true end
    local function sand(a, b) return all[b * 256 + a] end
    local function near_sand(m, k) if m == 0 then for i in pairs(ATLAS[k] or {}) do if SANDY[i] then return true end end end end
    local r
    for _ = 1, 30 do
      r = map() == 0 and walk(sand, "a beach")
      if r == "there" then break end
      if not r then                                    -- through a cave or a valley to a shore that has one
        local first = route(-1, nil, nil, near_sand)
        if not first or not take(links(map())[first]) then return false end
      end
      if not free() then talk_out() end
    end
    if r ~= "there" then return false end
    local a, b = pos()
    if a == x and b == y and not door then return true end
    for _ = 1, 6 do
      if at_sea() then break end
      if not occupied()[key(a, b + 1)] then press("A", 3, 200) end
      press("Down", 6, 24) press("A", 6, 60)
    end
    if not at_sea() then return false end
  end
  forget_ground()
  if door then return take(door) end
  local r = walk(function(a, b) return a == x and b == y + 1 end, "the sea before " .. x .. "," .. y)
  if r ~= "there" then return false end
  for _ = 1, 6 do if not at_sea() then break end press("Up", 6, 30) press("A", 6, 200) end
  forget_ground()
  return not at_sea()
end
local function sea_door(target)                        -- a cave that opens on the sea
  for _, l in ipairs(has_key(0x0C) and links(0) or {}) do if l.to == target and l.x and terrain(l.x, l.y + 1) == 8 then return l end end
end
-- The beach from which a map can be reached on foot, the nearest to its door; nil without the whale.
function beach_for(target)
  if map() ~= 0 or not has_key(0x0C) then return end
  local best, far
  for i = 0, 13 do
    local x, y = rom8(0x19C85 + 2 * i), rom8(0x19C86 + 2 * i)
    emu.frameadvance()
    local first = route(target, x, y)
    if first then
      local l = links(0)[first]
      local d = math.abs(l.x - x) + math.abs(l.y - y)
      if not far or d < far then best, far = { x, y }, d end
    end
  end
  return best
end
-- The Great Bird (Y with Nina in front, from when S C8 is set): over everything, and down on open ground (terrain 0) only.
function flying() return map() == 0 and rd8(0x100D) == 4 and rd8(0x12C1) ~= 2 and rd8(0x12C1) ~= 0x1C end
local function has_bird()
  for i = 0, 3 do if rd8(0x5050 + i) == 4 then return rd8(0x55D9) & 1 == 1 and rd8(0x55DE) & 1 == 0 end end   -- gone from S F0 on
  return false
end
function take_off()
  if flying() then return true end
  if map() ~= 0 or not lead("Nina") then return false end
  for i = 1, 6 do
    settle()
    if i % 2 == 0 then                                   -- some places will not do: a few steps away
      local a, b = pos()
      walk(function(p, q, t) return t == 0 and math.abs(p - a) + math.abs(q - b) == 2 + i end, "room to take off")
    end
    press("Y", 6, 30)
    for _ = 1, 40 do
      if not flying() then break end
      frames(10)
      if flying() and rd8(0x12C1) & 2 == 2 then frames(10) return true end
    end
  end
  return false
end
function fly(x, y)                                     -- to the field at x, y, and down
  if not take_off() then return false end
  for _ = 1, 400 do
    local a, b = pos()
    if a == x and b == y then break end
    local d = a ~= x and (a < x and "Right" or "Left") or (b < y and "Down" or "Up")
    local n = a ~= x and math.abs(a - x) or math.abs(b - y)
    if n > 3 then press(d, 4 * (n - 2), 4) else press(d, 2, 16) end
  end
  frames(20)
  local a, b = pos()
  if a ~= x or b ~= y then return false end
  for _ = 1, 3 do
    press("Y", 6, 60)
    for _ = 1, 20 do if not flying() then frames(20) forget_ground() return true end frames(5) end
  end
  return false
end
-- A field from where the target can be reached: near its own door first, else near the door of a way that leads there.
local NO_FIELD = {}
function field_for(target)
  local seen, list = {}, {}
  for i, l in ipairs(links(0)) do if l.x and l.to == target then table.insert(list, 1, i) else list[#list + 1] = i end end
  for _, i in ipairs(list) do
    local l = links(0)[i]
    for r = 1, l.x and not seen[i] and 9 or 0 do
      for dy = -r, r do
        for dx = -r, r, math.abs(dy) == r and 1 or 2 * r do
          local x, y = l.x + dx, l.y + dy
          if not seen[i] and x > 0 and y > 0 and x < 255 and y < 255 and terrain(x, y) == 0 and not NO_FIELD[key(x, y)] then
            emu.frameadvance()
            local open = reachable(x, y)
            if open[i] then
              for k in pairs(open) do seen[k] = true end
              emu.frameadvance()
              if route(target, x, y) then return { x, y } end
            end
          end
        end
      end
    end
  end
end
-- Jean as a giant frog (Y with him in front, world map only; $C3:1C70): hops two tiles, over a gap too, and swims in rivers and
-- lakes (terrain 9), not in the sea. Sten reaches from pole to pole (terrain A) there.
function in_party(id) for i = 0, 3 do if rd8(0x5050 + i) == id then return true end end return false end
function is_frog() return rd8(0x12C1) == 0x1A end
local function frog(on)
  for _ = 1, 6 do
    if is_frog() == on then return true end
    if in_battle() or rd8(A_REQ) == 4 then fight() elseif free() then press("Y", 4, 60) else frames(20) end
  end
  return is_frog() == on
end
local function lands(t) return t <= 2 or t == 6 or t == 9 or t == 10 or t == 15 end
-- The way to the first place from which route(target) knows on, or into a door that opens on the water: { x, y, how }; how: a number
-- is a step on foot, "hop" and "swim" are the frog's.
function frog_way(target)
  fresh_ground()
  local sx, sy = pos()
  local start = key(sx, sy)
  local from, how, q, h, n, known = { [start] = start }, {}, { start }, 1, 0, {}
  local door = {}
  for _, l in ipairs(links(0)) do if l.x and l.to == target then door[key(l.x, l.y)] = true end end
  local function back_from(k)
    local way = {}
    while k ~= start do table.insert(way, 1, { x = k % 256, y = k // 256, how = how[k], d = nil }) k = from[k] end
    return way
  end
  while h <= #q do
    local k = q[h] h = h + 1
    local x, y = k % 256, k // 256
    local on = ground(x, y)
    if on ~= 9 and not known[k] and h > 2 then           -- a shore not seen yet
      local open, all = reachable(x, y)
      n = 0 emu.frameadvance()
      for t in pairs(all) do known[t] = true end
      emu.frameadvance()
      if next(open) and route(target, x, y) then return back_from(k) end
    elseif h == 2 then local _, all = reachable(x, y) emu.frameadvance() for t in pairs(all) do known[t] = true end emu.frameadvance() end
    for i = 1, 4 do
      local dx, dy = DIRS[i][2], DIRS[i][3]
      local k1, k2 = key(x + dx, y + dy), key(x + 2 * dx, y + 2 * dy)
      if x + 2 * dx > 0 and x + 2 * dx < 255 and y + 2 * dy > 0 and y + 2 * dy < 255 then
        local t1, r1 = ground(x + dx, y + dy)
        if r1 then n = n + 1 end
        local function add(k3, s) if not from[k3] then from[k3], how[k3] = k, s q[#q + 1] = k3 end end
        if on == 9 then
          if t1 == 9 or t1 == 0 then add(k1, "swim")
          elseif t1 == 4 and door[k1] then add(k1, "swim") return back_from(k1) end
        else
          local t2, r2 = ground(x + 2 * dx, y + 2 * dy)
          if r2 then n = n + 1 end
          if can(t1) and on + t1 ~= 3 then add(k1, i) end  -- 1 and 2: a ledge, as in flood
          if not lands(on) then                          -- he cannot change on a tile that is only half ground
          elseif lands(t2) then add(k2, "hop") elseif t1 == 9 then add(k1, "hop") end
        end
      end
    end
    n = n + 0.3
    if n >= 40 then n = 0 THINKING = emu.framecount() emu.frameadvance() end
  end
end
function frog_go(way)
  if not lead("Jean") then return false end
  local i = 1
  while way[i] do
    if in_battle() or rd8(A_REQ) == 4 then fight() end
    if map() ~= 0 then return true end
    local w = way[i]
    if type(w.how) == "number" then                      -- on foot, as far as it goes
      while way[i + 1] and type(way[i + 1].how) == "number" do i = i + 1 end
      w = way[i]
      if not frog(false) then return false end
      if walk(function(a, b) return a == w.x and b == w.y end, "the shore") ~= "there" then return map() ~= 0 end
    else
      if not frog(true) then return false end
      local x, y = pos()
      local d = w.x > x and 2 or w.x < x and 4 or w.y > y and 3 or 1
      local ok = false
      for _ = 1, 12 do
        press(DIRS[d][1], 3, 6)
        for _ = 1, 50 do if not free() or rd8(0x0E52) == 0 and rd8(0x12C2) % 10 == 0 then break end emu.frameadvance() end
        if in_battle() or rd8(A_REQ) == 4 then fight() frames(20) if not frog(true) then return false end end
        if map() ~= 0 or mode() == 0 then break end
        local a, b = pos()
        if a == w.x and b == w.y then ok = true break end
        if a ~= x or b ~= y then return false end        -- somewhere else: plan again
      end
      if map() ~= 0 or mode() == 0 then
        wait_until(function() return free() or mode() == 4 end, 1500, "new map") frames(16)
        if not free() then talk_out() end
        return true
      end
      if not ok then return false end
    end
    i = i + 1
  end
  return frog(false)
end
local POLES = { { 145, 47, 4 }, { 143, 47, 2 }, { 197, 39, 4 }, { 195, 39, 2 } }      -- on the world map; the other side is two tiles on
-- A way over the world map that needs one of them. True when it was taken.
function across(target)
  if map() ~= 0 then return false end
  if in_party(6) then
    local _, all = reachable()
    emu.frameadvance()
    for _, p in ipairs(POLES) do
      if all[key(p[1], p[2])] and route(target, p[1] + 2 * DIRS[p[3]][2], p[2]) then
        note(string.format("pole at %d,%d for %X", p[1], p[2], target))
        return pole(p[1], p[2], p[3])
      end
    end
  end
  if in_party(5) then
    for _ = 1, 4 do
      local way = frog_way(target)
      if not way then return false end
      note(string.format("frog, %d steps, for %X", #way, target))
      if frog_go(way) then return true end
    end
  end
  return false
end
function goto_map(target, tries)
  local searched, flown, went_out = 0, false, {}
  for _ = 1, tries or 60 do
    if not free() then talk_out() end
    settle()
    if arrived(target) then return true end
    local here = map()
    local first = not flying() and route(target)
    local x, y = pos()
    local l = first and here == 0 and links(0)[first]
    local bird = has_bird() and (not first and (here == 0 or target ~= 0) or l and not flown and (not leads(0, l, target) or math.abs(l.x - x) + math.abs(l.y - y) > 40))
    local field = bird and here == 0 and field_for(target)
    local sand = not first and not at_sea() and not bird and not flying() and has_key(0x0C) and (here ~= 0 and { 0 } or beach_for(target))
    local cave = not first and not flying() and sea_door(target)
    if here == 0 and at_sea() then                       -- out of a cave on the water: ashore first
      if cave then swim(nil, nil, cave)
      else
        local bx, by, far
        for i = 0, 13 do
          local p, q = rom8(0x19C85 + 2 * i), rom8(0x19C86 + 2 * i)
          local d = math.abs(p - x) + math.abs(q - y)
          if not far or d < far then bx, by, far = p, q, d end
        end
        swim(bx, by)
      end
    elseif cave and (here == 0 or route(0)) then
      if here ~= 0 then goto_map(0) end
      swim(nil, nil, cave)
    elseif bird and here ~= 0 and route(0) then
      goto_map(0)
    elseif field then
      note(string.format("flies to %d,%d for %X", field[1], field[2], target))
      flown = fly(field[1], field[2])
      if not flown then NO_FIELD[key(field[1], field[2])] = true end
    elseif sand and here ~= 0 and target ~= 0 and route(0) then
      goto_map(0)
    elseif sand and here == 0 then
      note(string.format("swims to %d,%d for %X", sand[1], sand[2], target))
      swim(sand[1], sand[2])
    elseif not first and here ~= 0 and target ~= 0 and not went_out[here] and (in_party(5) or in_party(6)) and place(here) ~= place(target) and route(0) then
      went_out[here] = true                              -- there Jean or Sten may know a way
      goto_map(0)
    elseif here == 0 and (not first or links(0)[first].to == 0x36 and target ~= 0x36) and across(target) then   -- 36: the maze, whose gate is shut later on
      settle()
    elseif not first then
      searched = searched + 1
      if searched > 3 then fail(string.format("no way from %X to %X", here, target)) end
      note("no way on foot: looking for a lift or another way out")
      roam(function() return map() ~= here or route(target) ~= nil end, 40000)
    else
      local l = links(here)[first]
      note(string.format("%X: door %d to %X", here, first, l.to))
      local ok, why = take(l)
      if not ok or (map() == here and l.to ~= here) then SHUT[here .. "." .. first] = true note("shut: " .. tostring(why)) end
    end
  end
  fail(string.format("did not get to %X", target))
end

-- To one place of a map that is in pieces: where one arrives at x, y.
function goto_place(target, x, y)
  local at = target .. "." .. (y * 256 + x)
  for _ = 1, 40 do
    local first = route(-1, nil, nil, function(_, k) return k == at end)
    if not first then return false end
    if not take(links(map())[first]) then SHUT[map() .. "." .. first] = true end
    if not free() then talk_out() end
    local a, b = pos()
    if map() == target and math.abs(a - x) + math.abs(b - y) <= 2 then return true end
  end
  return false
end

-- Day and night turn on the world map only, two minutes round. To a town by day (or by night): outside until it is time.
function is_night() return rd8(0x0CB7) == 1 end
function goto_by_day(target, night)
  for _ = 1, 4 do
    goto_map(target)
    if is_night() == (night or false) then return true end
    goto_map(0)
    for _ = 1, 9000 do if is_night() == (night or false) or not free() then break end emu.frameadvance() end
  end
  return false
end

-- Make a member the leader (names as in IDS): the party turns round with L and R.
function lead(who)
  local id = IDS[who] or who
  for _ = 1, 10 do if members()[1].id == id then return true end press("R", 3, 70) end
  return members()[1].id == id
end
-- Sten reaches across a gap from the pole at x, y; d: index in DIRS. True when he stands on the other side.
function pole(x, y, d)
  local m = map()
  if not lead("Sten") then return false end
  if walk(function(a, b) return a == x and b == y end, "the pole") ~= "there" then return false end
  for _ = 1, 3 do
    face(d) press("Y", 4, 200) settle()                    -- Y: the leader's own ability
    local a, b = pos()
    if map() ~= m or math.abs(a - x) + math.abs(b - y) > 1 then return true end
  end
  return false
end
-- Over as many gaps of this map as it takes, until x, y (or a door there) can be walked to. True also when no gap is in the way.
function swing_to(x, y)
  local a, b = pos()
  local todo, seen = { { a, b, {} } }, {}
  while todo[1] do
    local at = table.remove(todo, 1)
    local _, from = reachable(at[1], at[2])
    for d = 0, 4 do
      if from[key(x + (d > 0 and DIRS[d][2] or 0), y + (d > 0 and DIRS[d][3] or 0))] then
        for _, p in ipairs(at[3]) do if not pole(p[1], p[2], p[3]) then return false end end
        return true
      end
    end
    local found, n = {}, 0
    for k in pairs(from) do
      seen[k] = true
      if terrain(k % 256, k // 256) == 10 then found[#found + 1] = k end
    end
    emu.frameadvance()
    table.sort(found)
    for _, k in ipairs(found) do
      for d = 1, 4 do
        local p, q = k % 256 + 2 * DIRS[d][2], k // 256 + 2 * DIRS[d][3]
        if not seen[key(p, q)] and terrain(p, q) == 10 then
          local way = { table.unpack(at[3]) }
          way[#way + 1] = { k % 256, k // 256, d }
          todo[#todo + 1] = { p, q, way }
        end
      end
    end
  end
  return false
end
-- At a Dragon God statue that stands at x, y: put this party together (names or ids, the hero first, up to four), as a player does.
function change_party(x, y, who)
  local want = {}
  for i, w in ipairs(who) do want[i] = IDS[w] or w end
  local function so()                                    -- whoever goes in front: that is lead()
    for i = 1, #want do
      local there = false
      for k = 0, 3 do there = there or rd8(0x5050 + k) == want[i] end
      if not there then return false end
    end
    return true
  end
  if so() then return true end
  if walk(function(a, b) return a == x and b == y + 1 end, "the statue") ~= "there" then return false end
  face(1) press("A", 3, 30)
  for _ = 1, 20 do if choice() then break end press("A", 3, 30) end
  if not choice() then talk_out() return false end
  press("Right", 3, 12) press("A", 3, 90)
  pick_members(want)
  if not free() then talk_out() end
  return so()
end
-- An inn or a statue: sleeping and saving are choices. sleep(slot) talks to the innkeeper.
function sleep(slot) say(1, 1) return try_talk(slot) end

-- ---- people and things ---------------------------------------------------------------------------------------------------
-- Go up to the person in `slot` and press A: true once a text opens. reach = 2 talks across a counter.
function talk(slot, reach)
  reach = reach or 1
  for _ = 1, 6 do
    if rd8(A_OCC + FIRST_PERSON + slot) < 0x80 then return false end
    local function beside(a, b) local x, y = person(slot) return (a == x and math.abs(b - y) == reach) or (b == y and math.abs(a - x) == reach) end
    local r = walk(beside, "person " .. slot)
    if not r then return false end
    if r == "event" then return true end
    local px, py = pos()
    local x, y = person(slot)
    for i = 1, 4 do
      if px + reach * DIRS[i][2] == x and py + reach * DIRS[i][3] == y then
        press(DIRS[i][1], 2, 0) press(DIRS[i][1] .. "+A", 4, 20)
        if not free() then return true end
      end
    end
  end
  return false
end
-- The person nearest to a tile (at most `far` steps away), since numbers change with the story. talk_near(x, y) goes up and talks it out.
function near(x, y, far)
  local best, d = nil, (far or 6) + 1
  for _, s in ipairs(people()) do local a, b = person(s) local e = math.abs(a - x) + math.abs(b - y) if e < d then best, d = s, e end end
  return best
end
function talk_near(x, y, far) local s = near(x, y, far) if not s then note("nobody near " .. x .. "," .. y) return false end return try_talk(s) end
function people() local t = {} for i = FIRST_PERSON, 25 do if rd8(A_OCC + i) >= 0x80 then t[#t + 1] = i - FIRST_PERSON end end return t end
-- Who is who comes from what they say, and is remembered: "inn", "items", "arms", "bank".
local TRADES = { ["staying with us"] = "inn", ["per night"] = "inn", ["Item Shop"] = "items", ["to the Armory"] = "arms", ["to the Bank"] = "bank" }
local function learn(slot, before)
  local t = said()
  if t == before then return end
  for words, trade in pairs(TRADES) do if string.find(t, words, 1, true) then remember(string.format("trade.%s.%X", trade, map()), slot) return trade end end
end
function try_talk(slot, trade)
  local before = said()
  local ok = talk(slot) or talk(slot, 2)                 -- the second: across a counter
  if ok then
    for _ = 1, 30 do if said() ~= before then break end emu.frameadvance() end
    frames(20) learn(slot, before)
    if trade then return ok end
    talk_out()
  else note("no answer from person " .. slot) end
  return ok
end
function examine(x, y)                                 -- stand beside a tile, face it, press A
  local function beside(a, b) return math.abs(a - x) + math.abs(b - y) == 1 end
  local r = walk(beside, "beside " .. x .. "," .. y)
  if not r then return false end
  if r == "event" then talk_out() return true end
  local px, py = pos()
  for i = 1, 4 do if px + DIRS[i][2] == x and py + DIRS[i][3] == y then face(i) press("A", 3, 30) end end
  talk_out()
  return true
end
local function chests(m)                               -- x, y, flag number: the game's object list ($C5:0000)
  local t, list = {}, rom16(0x50000 + 2 * m)
  if list == 0 or m > 0x26C then return t end
  local a = 0x50000 + list
  for _ = 1, 300 do
    local c = rom8(a)
    if c == 0x80 then break end
    if c == 0x8E or c == 0x90 or c == 0x92 or c == 0xAC or c == 0xAE then a = a + 2
    elseif c == 0x96 then a = a + 3 elseif c == 0x86 or c == 0x88 then a = a + 1
    else
      local extra = rom8(a + 2) & 0x20 ~= 0
      if c & 7 == 3 and extra then t[#t + 1] = { x = rom8(a + 1), y = rom8(a + 3), n = rom8(a + 4) } end
      a = a + (extra and 5 or 4)
    end
  end
  return t
end
function loot()                                        -- open every chest that can be reached on this map
  local n, tried = 0, {}
  local list = chests(map())
  if #list == 0 then return 0 end
  local _, from = reachable()
  for _, c in ipairs(list) do
    local near = false
    for d = 1, 4 do near = near or from[key(c.x + DIRS[d][2], c.y + DIRS[d][3])] ~= nil end
    if not near then tried[c.n] = true end
    if rd8(0x5630 + (c.n >> 3)) & (1 << (c.n & 7)) == 0 and not tried[c.n] then
      tried[c.n] = true
      local ok = examine(c.x, c.y)
      if ok and rd8(0x5630 + (c.n >> 3)) & (1 << (c.n & 7)) ~= 0 then n = n + 1 end
      if not free() then talk_out() end
    end
  end
  return n
end

-- ---- inns and shops --------------------------------------------------------------------------------------------------------------
-- The nearest one the robot has met: MEMORY "trade.kind.map" = person. The way there is any number of maps long.
local function nearest(kind)
  local seen, q, h = { [map()] = true }, { map() }, 1
  while h <= #q and h < 60 do
    local m = q[h] h = h + 1
    local slot = MEMORY[string.format("trade.%s.%X", kind, m)]
    if slot then return m, slot end
    for _, l in ipairs(links(m)) do if l.to < 0x200 and not seen[l.to] and (m ~= 0 or h == 2) then seen[l.to] = true q[#q + 1] = l.to end end
    emu.frameadvance()
  end
end
local function find_trade(kind)                          -- none known yet: ask round here
  if not nearest(kind) then explore(function() return nearest(kind) ~= nil end, 25000) end
  return nearest(kind)
end
function rest()                                        -- a night at the nearest inn
  local m, slot = find_trade("inn")
  if not m then note("no inn known") return false end
  goto_map(m) say(1, 1)
  try_talk(math.tointeger(slot))
  local p = members()[1]
  note(string.format("slept, HP %d of %d", p.hp, p.max))
  return p.hp == p.max
end
-- Buy so many of an item that the bag holds n of it, from an item shop ("items") or armory ("arms").
function stock(id, n, kind)
  local m, slot = find_trade(kind or "items")
  if not m then note("no shop known") return false end
  goto_map(m)
  if count(id) >= n or not try_talk(math.tointeger(slot), true) then return count(id) >= n end
  for _ = 1, 30 do if rd16(0x0D96) == 0x263 and rd8(A_SUB) == 4 then break end press("A", 3, 30) end
  frames(90)
  press("A", 3, 50)                                    -- Buy
  local first
  for _ = 1, 40 do
    if rd8(0x1CC3) == id then break end
    first = first or rd8(0x1CC3)
    press("Down", 3, 14)
  end
  while rd8(0x1CC3) == id and count(id) < n do
    local want, z = math.min(9, n - count(id)), zenny()
    for _ = 1, 12 do if rd8(0x1CC4) >= want then break end press("Right", 3, 10) end
    press("A", 3, 50)
    if zenny() == z then note("too dear") break end
  end
  for _ = 1, 14 do if free() then break end press("B", 3, 40) end
  if not free() then talk_out() end
  return count(id) >= n
end

-- Maps with the same number belong together and share a name.
function place(m) return m <= 0x26C and rom8(0x54C80 + 2 * m) or -1 end
-- Search a dungeon: every chest, every corner not walked yet, every door, nearest first, until done(). A corner is an 8x8 square;
-- squares are remembered per map, so lifts, pits and one-way drops that lead somewhere new are taken as they come.
function roam(done, budget)
  local been, used, f0, mark = {}, {}, emu.framecount(), story_mark()
  while emu.framecount() - f0 < (budget or 120000) do
    if not free() then talk_out() end
    settle()
    if done() then return true end
    if story_mark() ~= mark then mark = story_mark() local n = story_news() if n ~= "" then print("STORY " .. n .. string.format(" at %X", map())) end end
    local m = map()
    local function square(x, y) return m .. "." .. (x // 8) .. "." .. (y // 8) end
    local x, y = pos()
    been[square(x, y)] = true
    heal_up()
    if not NO_LOOT and not used["loot" .. square(x, y)] then used["loot" .. square(x, y)] = true loot() end
    if map() == m and free() then
      local _, from = reachable()
      for _, s in ipairs(people()) do                    -- everyone who can be reached, once
        local a, b = person(s)
        local k = "talk" .. m .. "." .. s
        for d = 1, 4 do if from[key(a + DIRS[d][2], b + DIRS[d][3])] and not used[k] and map() == m and free() then used[k] = 1 try_talk(s) if done() then return true end end end
      end
    end
    if map() == m and free() then
      -- nearest unseen square; doors count as something to try once the squares are done
      local spot
      local r = walk(function(a, b, q) if can_stand(q) and not been[square(a, b)] then spot = square(a, b) return true end return false end, "a new corner")
      if spot then been[spot] = true end
      if TRACE then print(string.format("roam %s from %d,%d: %s %s, now %d,%d", m, x, y, tostring(spot), tostring(r), pos())) end
      if not r then                                      -- a doorway that no door list has: a lift, a scene
        local gate
        local here = key(pos())
        for most = 0, 2 do                               -- those never tried first
          if not r then r = walk(function(a, b, q) if q == 4 and (used["gate" .. m .. "." .. key(a, b)] or 0) == most then gate = "gate" .. m .. "." .. key(a, b) return true end return false end, "a doorway") end
        end
        if gate then used[gate] = (used[gate] or 0) + 1 end
        if r then press("Up", 8, 60) settle() end
      end
      for dy = -2, 1 do for dx = -1, 1 do                -- the doorway at the other end of a lift leads back
        local ax, ay = pos()
        if r == "event" and terrain(ax + dx, ay + dy) == 4 then
          local g = "gate" .. map() .. "." .. key(ax + dx, ay + dy)
          used[g] = (used[g] or 0) + 1
        end
      end end
      if not r then
        local pick
        local open = reachable()
        for i, l in ipairs(links(m)) do
          local k = m .. "." .. i
          if open[i] and place(l.to) == place(m) and (not pick or (used[k] or 0) < (used[pick] or 0)) then pick = k PICK = l end
        end
        if not pick then return false end
        used[pick] = (used[pick] or 0) + 1
        if used[pick] > 4 then return false end
        take(PICK)
      end
    end
  end
  return done()
end

-- Look round until done() or the story moves: people first, then doors nobody went through since the story last moved.
function explore(done, budget)
  local talked, been, mark, f0 = {}, {}, story_mark(), emu.framecount()
  local function moved()
    if done() then return true end
    local now = story_mark()
    if now ~= mark then print("STORY " .. story_news() .. string.format(" at %X", map())) mark, talked, been = now, {}, {} end
    return false
  end
  local depth = {}
  while emu.framecount() - f0 < (budget or 200000) do
    if not free() then talk_out() end
    if moved() then return true end
    local m = map()
    local again
    for _, s in ipairs(people()) do
      if not talked[m .. "." .. s] then
        talked[m .. "." .. s] = true
        try_talk(s)
        if moved() then return true end
        if map() ~= m or next(talked) == nil then again = true break end
      end
    end
    if not again then
      local open, pick = reachable(), nil
      for i, l in ipairs(links(m)) do
        local k = m .. "." .. i
        if open[i] and (not been[k] or (pick and been[k] < been[pick.k])) and l.to < 0x200 then
          if not pick or (been[k] or 0) < (been[pick.k] or 0) then pick = { i = i, k = k } end
        end
      end
      if not pick then for i in pairs(open) do local k = m .. "." .. i if not pick or (been[k] or 0) < (been[pick.k] or 0) then pick = { i = i, k = k } end end end
      if not pick then
        if not roam(function() return map() ~= m or next(reachable()) ~= nil end, 40000) then fail("explore: shut in") end
      else
      been[pick.k] = (been[pick.k] or 0) + 1
      local ok, why = take(links(m)[pick.i])
      if not ok then note(tostring(why)) been[pick.k] = been[pick.k] + 20 end
      end
      if moved() then return true end
    end
  end
  return false
end

-- ---- goals -----------------------------------------------------------------------------------------------------------------
-- A story file calls goals{ { "name", done, act, budget = frames }, ... }. The driver tries each up to four times from its own
-- start (robot.py): after a failure it is more careful in battle, then stronger, and the last try is its own nose (explore).
-- FAST: no random battles and a strong party, to learn the way; the honest run comes after.
GOALS = {}
function goals(list) for _, g in ipairs(list) do GOALS[#GOALS + 1] = g end end
function strengthen(n) for _, p in ipairs(members()) do if p.id ~= 8 then emu.frameadvance() set_level(p.id, math.min(99, p.level + n)) end end heal() end
function fast()
  encounters(false)
  for _, p in ipairs(members()) do if p.level < 45 and p.id ~= 8 then emu.frameadvance() set_level(p.id, 45) end end
  heal()
end
function try_goal(i, try)
  local g = GOALS[i]
  RESULT, WHY = "failed", nil
  if try == 1 then
    if not free() then talk_out() end
    if g[2]() then RESULT = "already" return end
    savestate.saveslot(14) emu.frameadvance()
    careful = math.max(0, careful - 1)
  else
    savestate.loadslot(14) frames(4 + 13 * try)
    if lost > 0 or try >= 3 then careful = math.min(3, careful + 1) end
    if lost > 0 then strengthen(3) print("STRONGER: three levels more for " .. g[1]) end
  end
  if FAST then fast() end
  lost = 0
  local f0 = emu.framecount()
  if g[3] and try < 4 then g[3]() else explore(g[2], g.budget or 150000) end
  if not free() then talk_out() end
  if g[2]() then
    RESULT = "done"
    local f, k = emu.framecount() - f0, (FAST and "best.fast." or "best.") .. g[1]
    local best = tonumber(MEMORY[k])
    if not best or f < best then remember(k, f) end
    print(string.format("GOAL %s: %d:%02d%s, %s", g[1], f // 3600, f // 60 % 60, best and string.format(" (best %d:%02d)", best // 3600, best // 60 % 60) or "", diag()))
  else WHY = "it ran to the end, but the story did not move" end
end

-- For the person who teaches it: the map round here as text. Dots: can be reached; numbers: other ground; @ us; P people; o things.
function draw(r)
  local _, f = reachable()
  local cx, cy = pos()
  r = r or 14
  local who = {}
  for i = 1, 25 do if rd8(A_OCC + i) >= 0x80 then who[key(rd8(A_OCC_POS + 2 * i), rd8(A_OCC_POS + 2 * i + 1))] = i < FIRST_PERSON and "o" or "P" end end
  for y = math.max(0, cy - r), math.min(255, cy + r) do
    local s = string.format("%3d ", y)
    for x = math.max(0, cx - 2 * r), math.min(255, cx + 2 * r) do
      local k = key(x, y)
      local q = terrain(x, y)
      s = s .. (x == cx and y == cy and "@" or who[k] or (f[k] and can_stand(q) and ".") or (q == 3 and "#") or (q >= 16 and "+") or string.format("%X", q))
      if x % 12 == 0 then emu.frameadvance() end
    end
    print(s)
    emu.frameadvance()
  end
  print("x from " .. math.max(0, cx - 2 * r))
end
