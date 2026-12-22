-- Every spell cast in battle with the Definitive switches off and on: the turn ends, the AP of the table is taken,
-- attacks do damage. Start from late45. PASSES picks the passes (default both).
local function opt(v) game.command("option", v) end
local function w8(a, v) mainmemory.write_u8(a, v) end
local function w16(a, v) mainmemory.write_u16_le(a, v) end
opt("TextSpeed=2") opt("RandomBattles=0")
local ALL = { "DeEnemies", "DeItems", "DeSpells", "DeLearn", "DeStart", "DeLevels", "DeDrops", "DeShops", "DeWisdom", "DeStatus",
              "DeElements", "DeGear", "DeSkills", "DeFusion", "DeSmoke", "DeWarp", "DeBoombada", "DeNames", "DeEnding", "UncapDamage", "UncapStats" }
local FIELD = { [0x1D] = 1, [0x1E] = 1, [0x1F] = 1, [0x20] = 1 }          -- not to be cast in battle
local ATTACK = { [0x02] = 1, [0x05] = 1, [0x07] = 1, [0x0A] = 1, [0x21] = 1, [0x22] = 1, [0x23] = 1, [0x24] = 1, [0x25] = 1, [0x26] = 1, [0x27] = 1,
                 [0x28] = 1, [0x29] = 1, [0x2A] = 1, [0x2B] = 1, [0x30] = 1, [0x31] = 1, [0x32] = 1, [0x33] = 1, [0x34] = 1, [0x35] = 1, [0x36] = 1 }
party("Ryu")
battle(0xE6) frames(280)
for k = 0, 5 do local b = 0x1400 + 0x80 * k if rd8(b) ~= 0 then w16(b + 0x48, 20000) w16(b + 0x4A, 20000) end end
w16(0x1048, 400) w16(0x104A, 900)
savestate.saveslot(3) frames(3)
local function sum() local s = 0 for k = 0, 5 do local b = 0x1400 + 0x80 * k if rd8(b) ~= 0 then s = s + rd16(b + 0x48) end end return s end
local function run(ring)
  local out = {}
  for s = 1, 0x36 do if not FIELD[s] then
    savestate.loadslot(3) frames(2)
    if ring then w16(0x105E, 0x50) end
    for k = 0, 31 do w8(0x5420 + k, 0) end w8(0x5420, s)
    press("Down", 2, 8) press("Down", 2, 8) press("A", 2, 24) press("A", 2, 24)
    local ap, h, hp, f0 = rd16(0x104C), sum(), rd16(0x1048), emu.framecount()
    press("A", 2, 6)
    local spent, dmg, back = 0, 0, 0
    while emu.framecount() - f0 < (s >= 0x30 and s <= 0x36 and 1500 or 800) and in_battle() do
      local a = rd16(0x104C)
      if a < ap then if spent == 0 then h = sum() end spent = ap - a end
      back = math.max(back, rd16(0x1048) - hp)
      if spent > 0 then dmg = math.max(dmg, h - sum()) end
      emu.frameadvance()
    end
    out[s] = { spent, dmg, back, emu.framecount() - f0, in_battle() }
  end end
  return out
end
local function cost(s) return rom16(0x584F0 + 16 * s + 8) end
local r, wrong = {}, 0
local function bad(what, _, got) wrong = wrong + 1 print("WRONG " .. what .. ", not " .. tostring(got)) end
for pass = 0, 2 do
  for _, o in ipairs(ALL) do opt(o .. "=" .. (pass > 0 and 1 or 0)) end
  frames(4)
  r[pass] = run(pass == 2)
  for s = 1, 0x36 do local x = r[pass][s] if x then
    local want = cost(s) if pass == 2 then want = want - want // 2 end
    if s >= 0x30 and pass == 0 then want = 79 end                       -- the original's dragons take all of it
    if x[1] ~= want then bad(string.format("pass %d spell %02X takes %d", pass, s, want), false, x[1]) end
    if not x[5] then bad(string.format("pass %d spell %02X stays in battle", pass, s), false) end
    if ATTACK[s] and x[2] == 0 then bad(string.format("pass %d spell %02X does damage", pass, s), false) end
  end end
end
for s = 1, 0x36 do if r[0][s] then
  local t = string.format("%02X", s)
  for p = 0, 2 do local x = r[p][s] t = t .. string.format(" | AP %d damage %d healed %d", x[1], x[2], x[3]) end
  print(t)
end end
check("all spells cast as they should", wrong == 0, wrong)
