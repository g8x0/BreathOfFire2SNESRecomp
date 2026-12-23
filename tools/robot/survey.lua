-- The road atlas: loads every map once and notes, for each place one can arrive at, which doors can be reached from there
-- on foot. Lines "ATLAS map x,y: doors" for robot.py --survey. PART of PARTS splits the work between runs.
local arrivals = {}
for m = 0, 0x1EF do for _, l in ipairs(links(m)) do
  if l.to < 0x200 and l.to % PARTS == PART then local a = arrivals[l.to] or {} arrivals[l.to] = a a[l.ty * 256 + l.tx] = l.f or 2 end
end end
savestate.saveslot(13) emu.frameadvance()
for m = 0, 0x1EF do if arrivals[m] then
  local first = next(arrivals[m])
  savestate.loadslot(13) frames(3)
  if not tp(m, first % 256, first // 256, 2, true) or map() ~= m then print(string.format("SKIP %X", m))
  else
    frames(10)
    local known = {}
    for k in pairs(arrivals[m]) do
      emu.frameadvance()
      local x, y, line = k % 256, k // 256, nil
      for _, g in ipairs(known) do if g.from[k] then line = g.line end end
      if not line then
        local open, from = reachable(x, y)
        local t = {} for i in pairs(open) do t[#t + 1] = i end table.sort(t)
        line = table.concat(t, " ")
        known[#known + 1] = { from = from, line = line }
      end
      print(string.format("ATLAS %d %d %s", m, k, line))
    end
  end
end end
