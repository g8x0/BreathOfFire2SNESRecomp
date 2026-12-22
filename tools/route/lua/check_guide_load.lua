-- After 8_load.lua: the slot that was loaded brought its record.
frames(10)
local n = tonumber(game.command("guide", "count 2"))
check("the record came back with the save", n > 200, n)
print("digest " .. game.command("guide", "digest"))
