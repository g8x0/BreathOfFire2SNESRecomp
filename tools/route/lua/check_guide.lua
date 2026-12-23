-- The Field Guide (src/bof2_fieldguide.c): what it records, and that save states, rewind and the switch keep it right.
-- Start: a late state on the field with a full party (united shamans make the shaman check mean something).
local function opt(v) game.command("option", v) end
local function guide(c) return game.command("guide", c) end
local function digest() return guide("digest") end
opt("TextSpeed=0") opt("RandomBattles=0") opt("FieldGuide=0")
frames(4)
tp(0x4, 51, 50) frames(40)
savestate.saveslot(9) emu.frameadvance()

-- ---- nothing in the game changes -------------------------------------------------------------------------------
local ram = {}
for on = 0, 1 do
  savestate.loadslot(9) emu.frameadvance()
  opt("FieldGuide=" .. on) opt("MissableNotices=" .. on)
  for i = 1, 240 do joypad.set({ [({ "Left", "Up", "Right", "Down" })[i // 60 % 4 + 1]] = true }, 1) emu.frameadvance() end
  ram[on] = guide("ram")
end
check("memory is the same with it on and off", ram[0] == ram[1], ram[0] .. " and " .. ram[1])
opt("MissableNotices=0")

-- ---- maps ------------------------------------------------------------------------------------------------------
savestate.loadslot(9) emu.frameadvance()
guide("clear") frames(3)
local first = tonumber(guide("count 4"))
check("one screen seen", first >= 15 * 13 and first <= 17 * 15, first)
local x, y = pos()
check("where Ryu stands", guide(string.format("seen 4 %d %d", x, y)) == "1" and guide("seen 4 1 1") == "0")
for i = 1, 160 do joypad.set({ [({ "Left", "Up", "Right", "Up" })[(i + 39) // 40]] = true }, 1) emu.frameadvance() end
local more = tonumber(guide("count 4"))
check("walking shows more", map() == 4 and more > first, more)

-- ---- save states and rewind ------------------------------------------------------------------------------------
frames(20)
local then_ = digest()
savestate.saveslot(8) emu.frameadvance()
tp(0x7E) frames(30)
check("another map is another record", digest() ~= then_)
savestate.loadslot(8) frames(2)
check("a save state brings its record back", digest() == then_, digest() .. " / " .. then_)
frames(300)
tp(0x7E) frames(30)
local now = tonumber(guide("count 7E"))
game.command("rewind", "50") frames(3)
check("rewind takes back what was not yet seen", map() == 4 and tonumber(guide("count 7E")) == 0 and now > 0, guide("count 7E") .. " of " .. now)

-- ---- off and on ------------------------------------------------------------------------------------------------
savestate.loadslot(8) frames(2)
opt("FieldGuide=0")
savestate.saveslot(7) emu.frameadvance()
opt("FieldGuide=1") frames(2)
savestate.loadslot(7) frames(2)
check("a state from while it was off loads", map() == 4 and free())
opt("FieldGuide=1") frames(2)
savestate.saveslot(7) emu.frameadvance()
opt("FieldGuide=0") frames(2)
savestate.loadslot(7) frames(2)
check("a state from while it was on loads with it off", map() == 4 and free())
opt("FieldGuide=1") frames(2)

-- ---- monsters --------------------------------------------------------------------------------------------------
savestate.loadslot(9) emu.frameadvance()
opt("FieldGuide=1") frames(2)
guide("clear")
for i = 0, 3 do                                        -- strong enough to win anything
  local a = 0x1000 + 0xA0 * i
  if rd8(a) > 0 then for o, v in pairs{ [0x62] = 999, [0x64] = 999, [0x48] = 900, [0x4A] = 900 } do mainmemory.write_u16_le(a + o, v) end end
end
local want, kinds = {}, 0
for _, id in ipairs(enemies(0x24)) do want[id] = (want[id] or 0) + 1 end
battle(0x24) frames(150)
for id in pairs(want) do check("met " .. id, guide("met " .. id) == "1 0 0", guide("met " .. id)) end
savestate.saveslot(6) emu.frameadvance()
fight(20000) wait_until(free, 900, "field after the battle") frames(5)
for id, n in pairs(want) do check("beaten " .. id, guide("met " .. id) == "1 1 " .. n, guide("met " .. id)) kinds = kinds + 1 end
check("nothing else was met", (function()
  for id = 0, 199 do if not want[id] and guide("met " .. id) ~= "0 0 0" then return false end end return true end)(), kinds .. " kinds")
savestate.loadslot(6) frames(2)
for id in pairs(want) do check("a state in the battle: not beaten yet", guide("met " .. id) == "1 0 0") end

-- ---- shamans ---------------------------------------------------------------------------------------------------
-- The game fixed each bonus when the shamans were united. The page's sum must give those six numbers exactly at one of
-- the levels since; the ROM's level table takes the stats back down. Set GUIDE_NO_SHAMANS for a save of the original in the
-- Definitive Edition, whose level table is another.
savestate.loadslot(9) frames(2)
save_party()
for i = 0, 8 do
  local a = 0x51E0 + 64 * i
  local id, form, lv = rd8(a + 6), rd8(a + 16), rd8(a + 7)
  local at = 0x5540 + 16 * id
  if rd8(a) > 0 and not GUIDE_NO_SHAMANS and form > 0 and id > 0 and id < 8 and rd16(at) > 0 then
    local old, hit = {}, nil
    for k = 0, 63 do old[k] = rd8(a + k) end
    local want6 = {} for k = 0, 5 do want6[k + 1] = rd16(at + 2 * k) end
    local want_s = id .. " " .. table.concat(want6, " ")
    for l = lv, 2, -1 do
      if guide("shaman " .. i) == want_s then hit = l break end
      local g = {} for q = 0, 3 do local c = rom8(0x571B0 + 0x188 * id + 4 * (l - 2) + q) g[2 * q + 1], g[2 * q + 2] = c >> 4, c & 15 end
      for o, d in pairs{ [0x11] = g[3], [0x12] = g[4], [0x2C] = g[7], [0x2D] = g[8] } do mainmemory.write_u8(a + o, (rd8(a + o) - d) & 255) end
      mainmemory.write_u16_le(a + 0x13, rd16(a + 0x13) - g[6]) mainmemory.write_u16_le(a + 0x0E, rd16(a + 0x0E) - g[2])
    end
    for k = 0, 63 do mainmemory.write_u8(a + k, old[k]) end
    check("shaman sums of character " .. id, hit, "level " .. tostring(hit) .. ", now " .. lv .. ": " .. want_s)
  end
end

-- ---- township --------------------------------------------------------------------------------------------------
-- The scripts' flags at $7E:55E0: 0F founded, 20 grown, 50-55 the houses, 58-72 the people.
local keep = {} for i = 0, 15 do keep[i] = rd8(0x55E0 + i) end
local function flag(n, on)
  local a, b = 0x55E0 + (n >> 3), 1 << (n & 7)
  mainmemory.write_u8(a, on and (rd8(a) | b) or (rd8(a) & (255 - b)))
end
for n = 0x50, 0x72 do flag(n, false) end flag(0x0F, false) flag(0x20, false)
check("before the town: nobody is asked", guide("waiting 0") == "0")
flag(0x0F, true)
check("then they are", guide("waiting 0") == "1" and guide("waiting 26") == "1")
check("some only when it has grown", guide("waiting 19") == "0")
flag(0x20, true) check("grown", guide("waiting 19") == "1")
flag(0x50, true) flag(0x5A, true)
check("one tenant for a house", guide("tenant 0") == "2" and guide("waiting 0") == "0" and guide("tenant 1") == "-1")
for i = 0, 15 do mainmemory.write_u8(0x55E0 + i, keep[i]) end
opt("FieldGuide=0") opt("RandomBattles=3")
