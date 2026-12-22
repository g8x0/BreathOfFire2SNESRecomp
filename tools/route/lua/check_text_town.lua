-- Text speed in the places that wait for text: selling in a shop, a night at the inn, using an item from the menu.
-- Start from 7_save (HomeTown). Every speed must end with the same purse, HP and bag, and with the player free.
local HERB, WORM = 0x01, 0x1F
local function hp(v)
  if v then for _, a in ipairs{0x1048, 0x51E8} do mainmemory.write_u16_le(a, v) end end
  return rd16(0x51E8)
end
local function count(id) for i = 0, 99 do if rd8(0x5060 + 2 * i) == id then return rd8(0x5061 + 2 * i) end end return 0 end
local function out() for _ = 1, 20 do if free() then return true end press("B", 3, 40) end return free() end
give(HERB, 3) set_zenny(500)
savestate.saveslot(9) emu.frameadvance()

local function sell()
  tp(0x88) talk(0, 2)
  for _ = 1, 20 do if rd16(0x0D96) == 0x263 then break end press("A", 3, 40) end
  frames(90) press("Down", 3, 20) press("A", 3, 60)       -- Sell
  press("A", 3, 60) press("Left", 3, 20)                  -- the worm: "Really sell it?", from No to Yes
  press("A", 3, 60)
  local sold = zenny()
  return out() and sold
end
local function inn()
  hp(5) tp(0x8B) talk(0, 2)
  local f = emu.framecount()
  for _ = 1, 60 do if free() and zenny() < 500 then break end press("A", 3, 30) end
  frames(120) out()
  return emu.framecount() - f
end
local function use()
  hp(5) press("X", 3, 90) press("A", 3, 60) press("A", 3, 60) press("A", 3, 60)   -- Items, Use, into the bag
  press("Right", 3, 20) press("A", 3, 60) press("A", 3, 90)                        -- the herb, on the leader
  return out()
end
local first
for speed = 0, 2 do
  game.command("option", "TextSpeed=" .. speed)
  savestate.loadslot(9) emu.frameadvance()
  local sold = sell()
  local a = string.format("sell %s, worms %d", tostring(sold), count(WORM))
  savestate.loadslot(9) emu.frameadvance()
  local t = inn()
  local b = string.format("inn: zenny %d, HP %d, free %s", zenny(), hp(), tostring(free()))
  savestate.loadslot(9) emu.frameadvance()
  local ok = use()
  local c = string.format("herb: HP %d, herbs %d, free %s", hp(), count(HERB), tostring(ok))
  local all = a .. "; " .. b .. "; " .. c
  print(string.format("speed %d: %s (inn talk %d frames)", speed, all, t))
  if speed == 0 then
    first = all
    check("sold the worm for 2 zenny", a == "sell 502, worms 0")
    check("the inn took its price and healed", b:find("HP 24, free true") and not b:find("zenny 500"))
    check("the herb healed and was used up", c == "herb: HP 24, herbs 2, free true")
  else check("speed " .. speed .. " ends the same", all == first) end
end
game.command("option", "TextSpeed=0")
