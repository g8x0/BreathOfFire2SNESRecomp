-- Test levers for developers: go to any map, start any battle, set the party, levels and items, no encounters.
-- They only exist here, on the Lua bridge, which a player build does not contain. Loaded after bof2.lua.
-- Call them while Ryu can be moved (free()); they use the game's own requests, so the game does the work.

-- ---- maps ------------------------------------------------------------------------------------------------
local PORTALS, MAPS = 0x51800, 513
-- One 7-byte record: x, y, destination x, y, u16 map*4+facing, flags.
local function portal(o)
  local w = rom16(o + 4)
  return { x = rom8(o + 2), y = rom8(o + 3), to = w >> 2, face = w & 3 }
end
-- Where people arrive on every map: the first door elsewhere that leads there.
function entrances()
  if entry_of then return entry_of end
  local t = {}
  local function add(from, p) if p.to < 0x200 and p.to ~= from and not t[p.to] then t[p.to] = { p.x, p.y, p.face, from } end end
  for m = 0, 0x1FF do
    local o = PORTALS + rom16(PORTALS + 2 * m)
    if rom8(o) < 0x80 then
      for _ = 1, 2 do
        local n = rom8(o) o = o + 1
        if n > 60 and m > 0 then break end              -- not a door list; the world map has more
        for _ = 1, n do add(m, portal(o)) o = o + 7 end
      end
    end
    if m % 8 == 7 then emu.frameadvance() end
  end
  entry_of = t
  return t
end
-- Teleport. Without x, y: where a door would put him. True once Ryu can be moved there; false if the map
-- started a scene instead (it is then still the right map). try = true returns nil where it would stop.
function tp(m, x, y, facing, try)
  if not free() then fail("tp: Ryu cannot be moved now") end
  if not x then
    local e = entrances()[m]
    if not e then fail(string.format("tp: no door leads to map %X; give x, y", m)) end
    x, y, facing = e[1], e[2], e[3]
  end
  frames(16)
  mainmemory.write_u16_le(0x0C9B, map())
  mainmemory.write_u16_le(0x5030, m)
  mainmemory.write_u16_le(0x5033, x * 16 + 8)
  mainmemory.write_u16_le(0x5036, y * 16 + 12)
  mainmemory.write_u8(0x5038, facing or 2)
  mainmemory.write_u8(A_MODE, 0)                       -- what the end of a door step does ($C3:144A): load it
  for _ = 1, 600 do
    emu.frameadvance()
    if map() == m and mode() ~= 0 and (free() or mode() == 4) then break end
  end
  if map() ~= m or mode() == 0 then
    if try then return nil end
    fail(string.format("tp: did not arrive on %X", m))
  end
  frames(20)
  return free()
end

-- ---- battles ---------------------------------------------------------------------------------------------
-- Start formation f (0-255, table at ROM 0x57DF0) as a random encounter. bg is the battle's scene ($2C0-$2FF);
-- without it the plain field's. src/bof2_testtools.c puts the formation in; it works on any map.
function battle(f, bg, try)
  if not free() then fail("battle: Ryu cannot be moved now") end
  frames(16)
  mainmemory.write_u8(0x0CA7, 0)
  game.command("formation", string.format("%02X", f))
  mainmemory.write_u16_le(0x0CA8, bg or 0x2FE)
  mainmemory.write_u8(A_STEPS, 0)
  mainmemory.write_u8(A_REQ, 4)
  for _ = 1, 600 do if in_battle() then return true end emu.frameadvance() end
  if not try then fail(string.format("battle %02X did not start", f)) end
end
function enemies(f)                                    -- enemy ids of a formation
  local t = {}
  for i = 1, 5 do local e = rom8(0x57DF0 + 7 * f + i) if e ~= 0xFF then t[#t + 1] = e end end
  return t
end
-- encounters(false): $12DC counts steps since the last battle and the first four are always quiet, so holding
-- it at 0 is the game's own way of having none. bof2.lua's step() calls this. Scripted battles still happen.
no_encounters = false
function encounters(on) no_encounters = not on end

-- ---- party -----------------------------------------------------------------------------------------------
-- Records of 64 bytes at $51E0: +0 name, +4 bit 7 not joined, +6 id, +7 level, +8/+A HP, +C/+E AP, +10 guts,
-- +11 strength, +12 stamina, +13 agility, +16 weapon, armor, shield, helmet, 2 extras (words), +22/+24/+26 attack,
-- defense, speed, +28/+2C wisdom, +29/+2D luck, +2E EXP (24-bit). Spells: 32 bytes each from $5420.
local function w8(a, v) mainmemory.write_u8(a, math.min(v, 255)) end
IDS = { Ryu = 0, Bow = 1, Rand = 2, Katt = 3, Nina = 4, Jean = 5, Sten = 6, Spar = 7, Bleu = 8 }
local EXP, GAIN, SPELLS = 0x56880, 0x571B0, 0x5AA00
local ROSTER, LIVE = 0x51E0, 0x1040                    -- the first four records are the active ones, and the game
local function copy(from, to, n)                       -- works on copies of them at $1040, $A0 apart
  for i = 0, n - 1 do w8(to + i, rd8(from + i)) end
end
local save_live, load_live                             -- between the records and those copies: slot i is whoever stands i-th in the party
local function by_slot(f)
  for i = 0, 3 do
    local id = rd8(0x5050 + i)
    if id <= 8 then for k = 0, 8 do local r = ROSTER + 64 * k if rd8(r + 6) == id and rd8(r + 7) > 0 then f(LIVE + 0xA0 * i, r) break end end end
  end
end
function save_live()
  by_slot(function(l, r) if rd8(l + 6) == rd8(r + 6) and rd8(l + 7) > 0 then local joined = rd8(r + 4) copy(l, r, 64) w8(r + 4, joined) end end)
end
function load_live() by_slot(function(l, r) copy(r, l, 64) end) end
save_party = save_live
-- The same by who it is: R and L turn the copies and the list at $5050 round, but not the records.
local function each_live(f) for i = 0, 3 do local a = LIVE + 0xA0 * i if rd8(0x5050 + i) ~= 0xFF then f(a, record(rd8(a + 6))) end end end
local function save_who() each_live(function(a, b) local joined = rd8(b + 4) copy(a, b, 64) w8(b + 4, joined) end) end   -- the copy of someone new still says "not joined"
local function load_who() each_live(function(a, b) copy(b, a, 64) end) end
function record(id)
  for i = 0, 8 do local a = 0x51E0 + 64 * i if rd8(a + 6) == id then return a end end
  fail("no record for character " .. id)
end
local function add16(a, d, top) mainmemory.write_u16_le(a, math.min(rd16(a) + d, top or 999)) end
-- Raise a character to a level with the ROM's own EXP, gain and spell tables. Levels only go up.
function set_level(who, level)
  local id = IDS[who] or who
  save_who()
  local a = record(id)
  local from = rd8(a + 7)
  if level < from or level > 99 then fail("set_level: " .. who .. " is level " .. from) end
  if id == 8 then if level > from then fail("set_level: Bleu has no table of her own") end return end
  local g = { 0, 0, 0, 0, 0, 0, 0, 0 }                 -- HP AP strength stamina - agility wisdom luck
  for l = from, level - 1 do
    for i = 0, 3 do
      local b = rom8(GAIN + 0x188 * id + 4 * (l - 1) + i)
      g[2 * i + 1], g[2 * i + 2] = g[2 * i + 1] + (b >> 4), g[2 * i + 2] + (b & 15)
    end
  end
  add16(a + 0x0A, g[1]) add16(a + 0x0E, g[2])
  mainmemory.write_u16_le(a + 8, rd16(a + 0x0A)) mainmemory.write_u16_le(a + 0x0C, rd16(a + 0x0E))
  w8(a + 0x11, rd8(a + 0x11) + g[3]) w8(a + 0x12, rd8(a + 0x12) + g[4]) w8(a + 0x13, rd8(a + 0x13) + g[6])
  add16(a + 0x22, g[3]) add16(a + 0x24, g[4]) add16(a + 0x26, g[6])
  for _, o in ipairs{ 0x28, 0x2C } do w8(a + o, rd8(a + o) + g[7]) w8(a + o + 1, rd8(a + o + 1) + g[8]) end
  if level > from then
    for i = 0, 2 do w8(a + 0x2E + i, rom8(EXP + 0x126 * id + 3 * (level - 2) + i)) end
  end
  w8(a + 7, level)
  load_who()
  local o, list = SPELLS + rom16(SPELLS + 2 * id), 0x5420 + 32 * id
  while rom8(o) ~= 0 do
    if rom8(o) <= level then learn(list, rom8(o + 1)) end
    o = o + 2
  end
end
function learn(list, spell)
  for i = 0, 31 do
    local s = rd8(list + i)
    if s == spell then return end
    if s == 0 then w8(list + i, spell) return end
  end
end
function heal()
  save_who()
  for i = 0, 8 do
    local a = 0x51E0 + 64 * i
    mainmemory.write_u16_le(a + 8, rd16(a + 0x0A)) mainmemory.write_u16_le(a + 0x0C, rd16(a + 0x0E))
    w8(a + 5, 0)
  end
  load_who()
end
-- party("Ryu", "Bow", ...): one to four. Everyone in the party list must be among the first four records, or the
-- menu loops for ever ($C3:6A65), so the records are swapped into place. The map is loaded again for the walkers.
function party(...)
  local who = { ... }
  if #who < 1 or #who > 4 then fail("party: one to four") end
  save_live()
  for i = 1, 4 do
    local id = who[i] and (IDS[who[i]] or fail("party: who is " .. who[i])) or 0xFF
    w8(0x5050 + i - 1, id) w8(0x5054 + i - 1, id)
    if id ~= 0xFF then
      local a, b = record(id), ROSTER + 64 * (i - 1)
      for k = 0, 63 do local u, v = rd8(a + k), rd8(b + k) w8(a + k, v) w8(b + k, u) end
      w8(b + 4, rd8(b + 4) & 0x7F)
    end
  end
  load_live()
  for i = 1, 3 do                                      -- the walkers: slots of $A0 bytes from $1000
    local w = 0x1000 + 0xA0 * i
    if who[i + 1] then                                 -- like the leader's, but for number and sprite offsets
      copy(0x1000, w, 0x40)
      for k = 0x20, 0x2F do w8(w + k, 0) end
      w8(w + 0x0D, IDS[who[i + 1]]) w8(w + 0x0E, i) w8(w + 0x1A, 4 * i) w8(w + 0x1F, 0x20 + 2 * i) w8(w + 0x31, 0x40 * i)
    else w8(w, 0) end
  end
  local x, y = pos()
  return tp(map(), x, y, rd8(A_FACE))
end
-- ---- bag -------------------------------------------------------------------------------------------------
-- 40 pairs of id, count at $5060; 9 to a slot. Ids: item table ROM 0x70000, 16 bytes each, name first.
function item_name(id) local s = "" for i = 0, 7 do local c = rom8(0x70000 + 16 * id + i) if c == 0 then break end s = s .. string.char(c) end return s end
function give(id, n)
  for a = 0x5060, 0x50AE, 2 do
    if n <= 0 then return end
    if rd8(a) == 0 or (rd8(a) == id and rd8(a + 1) < 9) then
      local have = rd8(a) == id and rd8(a + 1) or 0
      local put = math.min(n, 9 - have)
      w8(a, id) w8(a + 1, have + put) n = n - put
    end
  end
  if n > 0 then fail("give: the bag is full") end
end
function set_zenny(n) mainmemory.write_u8(A_ZENNY, n & 255) mainmemory.write_u16_le(A_ZENNY + 1, n >> 8) end
