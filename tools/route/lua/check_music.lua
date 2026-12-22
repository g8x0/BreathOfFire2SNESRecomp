-- Music packs. Run by tools/sound/check_music.py, which makes a pack of pure tones (track N = 300+40*N Hz), records
-- the sound, and measures a second of it at every AT line: AT <frame> <track expected, 0 = none> <what>.
-- Start from 7_save (HomeTown). The pack has every track but 34 (the world map).
local function at(track, what) print(string.format("AT %d %d %s", emu.framecount(), track, what)) frames(70) end
local function song() return rd8(0xFFFE) end
local function opt(s) game.command("option", s) end
frames(60)
check("HomeTown plays song 13", song() == 0x13)
at(3, "a state made without the pack: the song starts as the track")
tp(0x2B) frames(60) check("a cave plays song 14", song() == 0x14) at(4, "another map, another track")
tp(0x88) frames(60) at(3, "back in town")
frames(120) at(3, "past the loop point")
-- the switch, live
opt("OriginalMusic=1") frames(60) at(0, "original music chosen while playing")
opt("OriginalMusic=0") frames(60) at(3, "and the pack again")
-- save states: the track and its place
savestate.saveslot(9) emu.frameadvance()
tp(0x2B) frames(60) at(4, "cave")
savestate.loadslot(9) frames(30) at(3, "state loaded: the town's track again")
opt("OriginalMusic=1") savestate.loadslot(9) frames(60) at(0, "a state made with the pack, loaded with original music")
opt("OriginalMusic=0") frames(60) at(3, "pack")
-- pause, stop, fade, by the game's own command queue
local function queue(c, p) local w = rd8(0xC2) mainmemory.write_u8(0x0AC0 + w, c) mainmemory.write_u8(0x0AC1 + w, p) mainmemory.write_u8(0xC2, (w + 2) & 0x7E) end
queue(0xF3, 0) frames(10) at(0, "music paused")
queue(0xF4, 0) frames(10) at(3, "and going on")
queue(0xF6, 4) frames(80) at(0, "faded out")
queue(0xF5, 4) frames(80) at(3, "faded in")
queue(0xF2, 0) frames(10) at(0, "stopped")
queue(0xFB, 0) frames(10) at(3, "started again")
-- a battle, and the field song after it
tp(0x2B) frames(60) at(4, "cave before the battle")
set_level("Ryu", 40) heal()
for n = 0, 1 do
  opt("AfterBattle=" .. n)
  print("BATTLE " .. emu.framecount())
  battle(0x01) frames(200) at(35, "battle track") fight() frames(60)
  print(string.format("AFTER %d %d", emu.framecount(), n)) at(4, "the cave's track after the battle, AfterBattle=" .. n)
end
opt("AfterBattle=0")
-- a song the pack does not have
tp(0x00, 100, 60, 2, true) frames(90) check("the world map plays song 32", song() == 0x32) at(0, "no track for it: the original plays")
tp(0x88) frames(60) at(3, "a track again")
-- a sound effect over the pack's music ($02, the menu's confirm)
queue(0x02, 0) at(3, "with a sound effect")
-- rewind across a change of song
tp(0x2B) frames(60) at(4, "cave")
game.command("rewind", "45") frames(30) check("the town song again", song() == 0x13) at(3, "rewound to the town")
-- volume
opt("PackVolume=5") frames(5) print("HALF " .. emu.framecount()) at(3, "pack volume 50%")
opt("PackVolume=0")
