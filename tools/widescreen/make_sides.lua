-- One save state in every battle ground, for make_sides.py. OUT, STATE, FIRST and LAST come from it.
for bg = FIRST, LAST do
  savestate.load(STATE) frames(3)
  if battle(0x20, bg, true) then
    frames(90) savestate.save(OUT .. string.format("%03X.sav", bg)) frames(3)
  end
end
