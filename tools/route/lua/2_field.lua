-- First field and doors: the bedroom, the church, the village, the grass in the way, the back mountain.
leave()
talk_out(6000, 100)                                    -- Father Ganer asks for Yua
check("church", map() == 0xD1)
leave()
check("Gate village", map() == 0x01)
talk(2) talk_out()                                     -- "isn't she at the back mountain?": only then
go(0x2A)                                               -- can the grass at 43,19 be cut
check("back mountain", map() == 0x2A)
go(0x21)
check("dragon's clearing", map() == 0x21)
