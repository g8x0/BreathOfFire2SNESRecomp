-- The five key items that open the story, each tried without and with it: nothing may happen without, the story must go
-- on with. From any save state late in the game. The rules are in src/bof2_locations.inc and docs/RANDOMIZER.md.
local function flag(base, n, on)
    local a, m = base + (n >> 3), 1 << (n & 7)
    if on ~= nil then mainmemory.write_u8(a, on and rd8(a) | m or rd8(a) & ~m) end
    return rd8(a) & m ~= 0
end
local function S(n, on) return flag(0x55C0, n, on) end
local function N(n, on) return flag(0x55E0, n, on) end
local function has(k) for i = 0, 15 do if rd8(0x50C0 + i) == k then return true end end return false end
local function key(k, on)
    for i = 0, 15 do if rd8(0x50C0 + i) == k then mainmemory.write_u8(0x50C0 + i, 0) end end
    for i = 0, 15 do if on and rd8(0x50C0 + i) == 0 then mainmemory.write_u8(0x50C0 + i, k) return end end
end
local function story(chapter, stage, step, sub)
    mainmemory.write_u8(0x0C8C, chapter) mainmemory.write_u8(0x0C8D, stage or 0)
    mainmemory.write_u8(0x0C8E, step or 0) mainmemory.write_u8(0x0C8F, 0) mainmemory.write_u8(0x0C90, sub or 0)
end
local function at() return rd8(0x0C8D), rd8(0x0C8E), rd8(0x0C90) end
encounters(false)

savestate.saveslot(15) emu.frameadvance()

local function try(name, k, setup, act, moved)
    for _, on in ipairs{false, true} do
        savestate.loadslot(15) frames(30)
        setup() key(k, on)
        act()
        check(name .. (on and ": the story goes on with it" or ": nothing without it"), moved() == on,
            string.format("map %X, %d,%d, stage %X/%X/%X", map(), rd8(A_X), rd8(A_Y), at()))
    end
end

try("D-R-Key", 0x03, function() for n = 0x0E, 0xFF do S(n, false) end story(1) end,
    function() tp(0x80, 20, 26, 0) for _ = 1, 4 do press("Up", 8, 8) press("A", 4, 20) end talk_out(1200, 60) frames(60) end,
    function() return S(0x0E) or map() ~= 0x80 or rd8(A_Y) < 25 end)
try("Royal Ring", 0x09, function() for n = 0x15, 0x5C do S(n, true) end S(0x5D, false) story(3) end,
    function() tp(0x10B, nil, nil, nil, true) frames(400) end, function() local _, step = at() return step > 0 end)
try("Whale Bell", 0x0C, function() N(0x0E, false) story(4) end,
    function() tp(0, 68, 95, 0) for _ = 1, 3 do press("A", 4, 30) end end, function() return N(0x0E) end)
try("Evidence", 0x12, function() S(0xDA, false) S(0xCB, true) story(7) end,
    function() tp(0x67, 0x16, 0x34, 0) frames(60) end, function() local stage, step = at() return stage == 0x0E and step >= 8 end)
try("Evrai Rx", 0x0F, function() S(0xD9, false) story(7) end,
    function() tp(0x129, nil, nil, nil, true) frames(60) end, function() return (at()) == 0x14 end)
