-- Save at the Dragon God statue in HomeTown. The save block $5000 carries the game's SAN!BOF2 tag.
leave()
walk_to(59, 52)
face(1)                                                -- up
press("A", 3, 40)
check("the statue answers", mode() == 4)
local before = rd16(0x500D) + 65536 * rd16(0x500F)     -- slot summary, filled in as the game saves
talk_out(6000, 60)
check("save written", rd16(0x500D) + 65536 * rd16(0x500F) ~= before)
