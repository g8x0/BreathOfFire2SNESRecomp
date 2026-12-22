-- Before 1_newgame or 8_load, for a translation with its own start (docs/LANGUAGES.md): skip its first-start check of
-- the ROM and its opening, up to the game's own title program. Its options screen has one row more.
-- German: a script with OWN_CODE = "de" goes before this one, for its letter grid.
OWN_CODE = OWN_CODE or true
for _ = 1, 120 do
  if map() == 0x26C and rd16(0x0D96) == 0x26C then break end
  press("Start", 4, 56)
end
check("title program", map() == 0x26C)
