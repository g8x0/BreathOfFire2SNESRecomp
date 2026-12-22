-- First part of tools/route/check_palette.py: SAVE PALETTES in the field and in a battle. From late45.
frames(20)
check("saved in the field", game.command("palette", "save") == "1")
encounters(false) battle(0x24) frames(150)
check("saved in battle", game.command("palette", "save") == "1")
