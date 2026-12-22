-- The first battle: a Beak goes for Yua. Won with plain attacks; it pays 5 zenny (or a multiple, ZennyRate).
local z, n = zenny(), battles or 0
talk(0)                                                -- the walk to her may already end in the battle
for _ = 1, 1200 do
  if (battles or 0) > n then break end
  if in_battle() then fight() else emu.frameadvance() end
end
check("battle won", (battles or 0) > n and zenny() > z and (zenny() - z) % 5 == 0, "zenny " .. zenny())
