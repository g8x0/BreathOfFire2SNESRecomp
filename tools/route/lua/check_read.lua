-- Text read aloud: one conversation with pages and a choice, a shop, and a battle. Run by tools/sound/check_read.py,
-- which looks at what would be spoken. Start from 7_save (HomeTown, beside the statue).
walk_to(59, 52) face(1) frames(20)
local function out() for _ = 1, 40 do if free() then return end press("B", 3, 40) end fail("still talking") end
press("A", 3, 300)
game.command("hud", "caption0.bmp")
press("A", 3, 240) game.command("hud", "caption1.bmp") talk_out()
tp(0x88) talk(0, 2) frames(150) press("A", 3, 150) out()
tp(0x2B) set_level("Ryu", 40) heal() battle(0x01) fight() talk_out()
check("free again", free())
