-- The "max stats" cheat (src/bof2_stats.c). Start from late45 or any save with a full party.
local function opt(v) game.command("option", v) end
local REC = 0x51E0
local function shown(i) local a = REC + 64 * i return string.format("%d %d %d %d %d", rd16(a + 0x22), rd16(a + 0x24), rd16(a + 0x26), rd8(a + 0x28), rd8(a + 0x29)) end
local function own(i, from, to) local s = "" for k = from, to do if k < 0x22 or k > 0x29 then s = s .. string.format("%02X", rd8(REC + 64 * i + k)) end end return s end
local function all(want) for i = 0, 8 do if shown(i) ~= want then return false end end return true end
local TOP, NEW = "511 511 511 255 255", "999 999 999 255 255"
opt("RandomBattles=0") opt("TextSpeed=2") frames(4)
local stats, rest = {}, {} for i = 0, 8 do stats[i], rest[i] = shown(i), own(i, 0, 63) end
opt("MaxStats=1") frames(4)
check("everyone at the top", all(TOP), shown(0))
opt("UncapStats=1") frames(4) check("999 with uncapped stats", all(NEW), shown(0))
opt("UncapStats=0") frames(4) check("511 again", all(TOP), shown(0))
for i = 0, 8 do check("nothing else of record " .. i .. " changed", own(i, 0, 63) == rest[i]) end
opt("MaxStats=0") frames(4)
for i = 0, 8 do check("off: record " .. i .. " as before", shown(i) == stats[i], shown(i) .. " was " .. stats[i]) end
-- A battle with levels, the cheat on
opt("MaxStats=1") opt("ExpRate=8") frames(4)
local lead = rd8(0x5050) local level = rd8(REC + 64 * lead + 7)
for n = 1, 4 do
  battle(0xE6)
  local b = 0x1000 check("the fighter has them", rd16(b + 0x62) >= 511 and rd16(b + 0x64) >= 511 and rd16(b + 0x66) >= 511, string.format("%d %d %d", rd16(b + 0x62), rd16(b + 0x64), rd16(b + 0x66)))
  fight()
  wait_until(free, 900, "field") frames(4)
  if rd8(REC + 64 * lead + 7) > level then break end
end
check("a level was gained", rd8(REC + 64 * lead + 7) > level, level .. " to " .. rd8(REC + 64 * lead + 7))
check("still at the top", all(TOP), shown(lead))
opt("ExpRate=0") opt("MaxStats=0") frames(4)
for i = 0, 8 do check("off: record " .. i .. " is the game's own sum", shown(i) == game.command("stats", tostring(i)), shown(i)) end
check("off: not below what it was", tonumber(shown(lead):match("%d+")) >= tonumber(stats[lead]:match("%d+")), shown(lead) .. " was " .. stats[lead])
check("the rules byte is the original's", rd8(0x51DA) == 0)
