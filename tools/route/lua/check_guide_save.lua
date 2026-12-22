-- Saving at the statue keeps the Field Guide's record beside the save. Start: the 6_menu state, BOF2_OPTIONS=FieldGuide=1
-- and an empty data folder. Then run 8_load.lua check_guide_load.lua in a new process with the same folder.
local function guide(c) return game.command("guide", c) end
leave() walk_to(59, 52) face(1) press("A", 3, 40)
check("the statue answers", mode() == 4)
talk_out(6000, 60) frames(30)
check("maps are in the record", tonumber(guide("count 2")) > 200, guide("count 2"))
local d = guide("digest")
print("digest " .. d)
guide("clear") check("cleared", tonumber(guide("count 2")) == 0)
guide("reload") guide("load 0")
check("the file gives the same record back", guide("digest") == d, guide("digest"))
-- Notes: X puts one, Left and Right on the Notes page choose what it says, X twice takes it away.
local function press_in(keys) guide("panel 512 " .. keys .. " " .. (os and os.getenv and os.getenv("TEMP") or ".") .. "/guide-check.ppm") end
press_in("X") check("a note", guide("note") == "1")
local one = guide("digest")
press_in("RRRRRr") check("it says something else", guide("note") == "1" and guide("digest") ~= one)
one = guide("digest")
guide("save 1") guide("clear") guide("reload") guide("load 1")
check("the second slot has the note", guide("note") == "1" and guide("digest") == one)
guide("load 0") check("the first has not", guide("note") == "0" and guide("digest") == d)
guide("load 1") press_in("RRRRRXX") check("the note is gone", guide("note") == "0")
