-- A few minutes of everything a player does all the time, for a quick look at a setup. Start: a save in HomeTown beside the statue, chapter 6.
local n = 0
local function picture(what) n = n + 1 game.command("shot", string.format("%scheck%d.bmp", OUT, n)) print("SAY picture " .. n .. " " .. what) end
local party, herbs, asleep
goals{
  { "change the party", function() return party end, function()
    picture("town")
    party = change_party(59, 51, { "Ryu", "Sten", "Bow", "Nina" })
  end },
  { "buy herbs", function() return herbs end, function()
    local before = count(0x01)
    stock(0x01, before + 3)
    herbs = count(0x01) >= before + 3
  end },
  { "menu", function() return menu_seen end, function()
    press("X", 3, 150) picture("menu")
    press("A", 3, 60) picture("menu, first entry")
    for _ = 1, 14 do if free() then break end press("B", 3, 24) end
    menu_seen = free()
  end },
  { "walk to Township", function() return map() >= 5 and map() <= 0xD end, function()
    local real = fight
    local seen = false
    fight = function(cap)
      if not seen then seen = true frames(330) picture("random battle") end
      return real(cap)
    end
    goto_map(TOWNSHIP)
    fight = real
    picture("Township")
  end },
  { "talk to everyone near", function() return talked end, function()
    local k = 0
    for _, s in ipairs(people()) do if k < 6 and try_talk(s) then k = k + 1 end end
    talked = k > 0
  end },
  -- last: a battle started by hand leaves the party where its scene plays
  { "story battle", function() return beaten end, function()
    boss_battle(0x2C)
    frames(150) picture("story battle")
    fight()
    beaten = lost == 0
  end },
}
