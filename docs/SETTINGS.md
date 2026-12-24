# Every setting

All 137 settings of the Breath of Fire II Companion, page by page, with what they are set to on a fresh install. Nearly all of them are also in
the in-game menu (**Esc**, or **Select+L** on a controller), under the same names. You never have to edit a file.

The randomizer and Archipelago have pages of their own: [RANDOMIZER.md](RANDOMIZER.md), [ARCHIPELAGO.md](ARCHIPELAGO.md).
What a page's features do in detail is in the other documents of this folder.

<!-- Written by tools/settings_doc.py from launcher/NativeConfig.cs. Change the text there. -->

**Pages:** [Game](#game) · [Gameplay](#gameplay) · [Battles and menus](#battles-and-menus) · [Field Guide](#field-guide) · [Definitive](#definitive) · [Stats and timer](#stats-and-timer) · [Comfort](#comfort) · [Widescreen](#widescreen) · [Display](#display) · [Filters](#filters) · [GBA version](#gba-version) · [Performance](#performance) · [Audio](#audio) · [Music](#music) · [Reading](#reading) · [Language](#language) · [Input](#input) · [Hotkeys](#hotkeys) · [RetroAchievements](#retroachievements)

## Game

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Resume where you left off** | Off | Off, On | Quitting saves the moment into save-state slot 1, and the next start carries on from it. Anything you keep in slot 1 is replaced each time. The game's own saves are not touched. |
| **Fast-forward speed** | As fast as possible | As fast as possible, 2x, 3x, 4x, 6x, 8x, 16x | How fast the game runs while you hold the fast-forward key (Tab). The fixed speeds are upper limits: a slower computer may not reach the higher ones. |
| **Rewind** | On | Off, On | Keeps the last few seconds so you can step back with the Rewind key. Off uses a little less memory. |
| **Rewind length** | 6 seconds | 6 seconds, 12 seconds, 24 seconds | How far back you can go. Longer uses more memory. |
| **Record for problem reports** | On | Off, On | Keeps the last seconds of play in memory, so a report you make with Report a problem in the in-game settings can show how it happened. Nothing is written until you save a report, and nothing is ever sent by itself. |

## Gameplay

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Text speed** | Original | Original, Fast, Instant | How fast dialogue appears. Pauses, choices and scenes that play by themselves keep their timing. |
| **Run** | Off | Off, Hold B, Always | Walk at twice the speed. With Always, hold B to walk. Slow ground stays slow. |
| **Random battles** | Normal | Off, 1/4 as many, Half as many, Normal, 2x, 3x, 4x, 8x, 16x | How often enemies attack while you walk. Story and boss battles always happen. |
| **Better Holy Scarf and Collar** | Off | Off, On | The Holy Scarf (HolySF) halves random battles and the Collar doubles them, on anyone in the party. In the original they change little, about a quarter, and only on the member in front. |
| **Battle speed** | Normal | Normal, 2x, 3x, 4x | How fast attacks, spells and enemy turns play out. Battle menus and messages keep their speed, and so does the music. |
| **Experience** | 1x | 1x, 2x, 3x, 4x, 5x, 6x, 7x, 8x, 16x | Multiplies the experience each battle gives. |
| **Zenny** | 1x | 1x, 2x, 3x, 4x, 5x, 6x, 7x, 8x, 16x | Multiplies the money each battle gives, up to 65535 a battle. |
| **Max stats** | Off | Off, On | A cheat: everyone in the party has the highest attack, defence, agility, wisdom and luck. HP and AP stay as they are. Off gives your own stats back. |
| **Smooth battles** | Off | Off, On | Removes the slowdown the original has in busy battles. New, and tested less than the rest. |
| **Fix crashes in the original game** | On | Off, On | Stops crashes the original game has, like trading in a priceless item at a shop. Changes nothing else. |
| **The Ag-Up spell works** | Off | Off, On | In the original, the spell Ag-Up does nothing. On, it doubles the fighter's agility until the battle ends. |
| **Shamans change luck** | Off | Off, On | In the original, the luck bonus of united shamans is never added. On, it is. You see it the next time the game works out that character's stats, for example when you change equipment. |
| **Kuwadora's last phase** | Off | Off, On | Below a quarter of his HP, Kuwadora should start casting spells. In the original he never does. On makes that fight harder. |
| **Babaruku's spells** | Off | Off, On | Babaruku should choose his spells by how much HP he has left. In the original he looks at the HP of your first fighter instead. He also misjudges when to drain AP, and his own Shield spell weakens him. |
| **Enemies mind their HP and AP** | Off | Off, On | Guardian cures himself when he is badly hurt, the old man helps every Guardeye, and some enemies drain AP or stop casting when theirs runs low. In the original these checks never work. On makes some fights harder. |

## Battles and menus

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Enemy HP** | Off | Off, Bars, Bars and numbers | In battle, shows a gauge under each enemy you can see. Bars and numbers also shows how many HP it has left. |
| **Compare gear in shops** | Off | Off, On | When you buy gear, each portrait shows how it would change attack or defense, and V how it would change vigor. E means that member wears it now. In widescreen, a list beside the picture shows everyone who has joined. The equip page says "same" when a thing changes nothing. |
| **Show what you own in shops** | Off | Off, On | When you buy, shows how many you have in the bag and in storage, and how many are worn. |
| **Clearer descriptions** | Off | Off, On | Attack spells tell their element, power and target. Accessories and gear with a hidden bonus tell what it is. |
| **Keep the bag in order** | Off | Off, On | Sorts the bag and joins stacks each time you open the menu, a shop or a battle, as Clean in the item menu does. Undoes an order you made by hand. |

## Field Guide

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Keep the Field Guide** | Off | Off, On | Records where you have been and what you have fought, from now on, and keeps it with each save: maps with their chests, the world map, monsters, shamans, your town and your own notes. Nothing in the game changes. |
| **Key** | M | M, N, G, J, K, None | Opens the Field Guide while you walk. The game waits meanwhile. The same key, Esc or B closes it. |
| **Controller button** | R3 | R3, L3, First right paddle, First left paddle, Second right paddle, Second left paddle, None | Opens the Field Guide while you walk. L3 and R3 are the stick clicks. With Select held, R3 still opens rewind. On an Android handheld, C is the first left paddle and Z the first right one. |
| **Monster details** | Once beaten | Once beaten, Once met | When the guide tells a monster's strength, weak spots and drops. |
| **Spoilers** | Off | Off, On | Also shows what you have not found: chests, hidden items, and who can live in your town and what they do. |
| **Missable notices** | Off | Off, On | A short line when someone here could move to your town. Each house takes one person for good. Works without the Field Guide too. |
| **Map window** | Off | Off, On | The guide's map in a second window beside the game. Tab in it turns the page. Needs the Field Guide. |

## Definitive

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Change party** | Off | Off, Button, Button and Start | Opens the game's own party screen while you walk, almost anywhere. The button is your own, not the game's: L3 (the left stick, pressed) on a controller and E on the keyboard. Change it under Controllers and Keyboard. Start does nothing while you walk in the original, so it can open the screen too. B leaves without a change. It stays closed until you have a home in Township and five members, and where the story needs certain members; a message then says why. |
| **Shared experience** | Off | Off, Half, Full, Equal | Members who stay out of the fight learn too. Half and Full give each of them that share of the battle's experience, and the fighters keep all of theirs. Equal gives everyone the full amount and first lifts everybody to the most experience anyone has. Members who are knocked out get nothing. Only fighters announce new levels. |
| **Uncapped damage** | Off | Off, On | A hit can do up to 9999 instead of 999, and the number shows four digits. |
| **Uncapped stats** | Off | Off, On | Attack, defence, agility and AP of your members go up to 999 instead of 511. Wisdom and luck stay at 255 at most, and enemies keep the old limit. Turning it off again cuts what is above 511. |
| **Enemies** | Off | Off, On | Definitive numbers for HP, attack, defence, agility, wisdom, experience and zenny of enemies, their weaknesses, and how strong their own attacks are. |
| **Items and gear** | Off | Off, On | Definitive strengths, prices, wearers and effects of weapons, armour and items. Three new items come with it: an apple, a sword of the Goo King and the weapon Ouroboros. Turning it off leaves items you own in your bag, with the original numbers. |
| **Spells** | Off | Off, On | Definitive strength, AP cost and element of spells. Dragons cost a fixed amount of AP instead of all of it. |
| **Spell learning** | Off | Off, On | Who learns which spell at which level, as in the Definitive Edition: Nina gets Warp and Jean gets Exit. Spells already learned stay. |
| **Starting members** | Off | Off, On | Members who join from now on start with the Definitive stats and gear. Those who already joined do not change. |
| **Experience and level gains** | Off | Off, On | Definitive experience for each level, and what each level gives. Levels already reached stay as they are, and progress to the next level is carried over both ways. |
| **Item drops** | Off | Off, On | What enemies leave behind, and how often. |
| **Shop goods** | Off | Off, On | One shop sells another helmet. |
| **Spells hurt enemies more** | Off | Off, On | Wisdom no longer shields enemies: every spell does about 124% of its base damage to them, instead of 88 to 116%. Your members keep the protection of their own wisdom. |
| **Status spells hit more** | Off | Off, On | Sleep, silence and the like work more often, for you and for enemies. Holy light never misses the undead. |
| **Element guards add up** | Off | Off, On | Each piece of gear against an element takes more off a hit: half with one, a quarter with two, nothing gets through three. |
| **Stronger gear effects** | Off | Off, On | DreamBR halves AP costs. DmndBR and KingHT stop instant death. LifeBR halves elemental spells, and with SacredSH and SilverHT halves the chance of status spells. LoveBR, LifeBR and life armour each give back 1 HP a step, and Spar regains 1 HP a step. |
| **Better skills** | Off | Off, On | Wake, Nature and Will succeed more often. |
| **Fusion lasts** | Off | Off, On | A member united with shamans stays so at low HP. Only a knockout parts them. |
| **Smoke stops battles** | Off | Off, On | The Smoke spell and item keep all random battles away for 128 steps. In the original they only make them rarer, for 64. |
| **Warp to Dologany** | Off | Off, On | Dologany is on the Warp list once you have been there. |
| **Easier Boombada** | Off | Off, On | Twenty lessons are enough to learn the spell. In the original it takes luck as well. |
| **Definitive names** | Off | Off, On | Items, gear and monsters have the names of the Definitive Edition, shortened to the eight letters that fit the original's windows. A small sign in front of each weapon and piece of armor shows its kind: sword, dagger, bow, claws, staff, ring, whip, armor, clothes, helmet, shield or gloves. The story text keeps the old names, and so do people in it. |
| **Play on after the ending** | Off | Off, On | When the last picture of the ending stands still, any button takes the party back to the world, before the last battle. Ryu keeps the strength of Infinity: 300 attack, 250 defence, 150 agility and 100 wisdom more. Save as usual. In the original the game stops at that picture. |

## Stats and timer

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Lifetime stats** | Off | Off, On | Counts battles, enemies, the biggest hit, knock-outs, fish, steps, zenny and play time, for each save and for everything you have played. See them with Show stats in the in-game settings. Your saves are not touched. |
| **Speedrun timer** | Off | Off, Real time, Game time, Both | Real time is the clock on the wall. Game time counts the game's own frames and stops while the settings are open. Times and splits are kept in the speedrun folder. |
| **Timer starts with** | A new game | A new game, Any save file | What starts a run: a new game, or any save file you choose. |
| **Splits** | All bosses | All bosses, My own list | All bosses, in any order, ending with the last battle. Your own list is splits.json in the speedrun folder; start from splits.example.json there. |
| **Timer on screen** | Top right | Top right, Top left, Bottom right, Bottom left, Hidden | The corner it is shown in. Hidden, it still counts. |

## Comfort

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Reduce flashing** | Off | Off, On | Dims the picture when it flashes, so it brightens slowly. Lowers the risk for photosensitive players but cannot promise the game is safe. |
| **Wave effects** | On | On, Off | Ripples in some places, spells and scenes. Off holds the picture still. |

## Widescreen

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Widescreen** | Off | Off, On | Shows more of towns, dungeons and the world map at the sides instead of black bars. Menus and story pictures keep their original width. Also in the in-game settings. |
| **Shape** | Fit the screen | Fit the screen, 16:9, 21:9, 32:9 | How wide the picture gets. Fit fills the window or screen you have, up to 32:9. |
| **Battle sides** | Art | Art, Blur, Black | Battle grounds were drawn only as wide as the original screen. Art carries the ground on with its own tiles, Blur fills the sides with a soft blur, and Black leaves them empty. |

## Display

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Window or fullscreen** | Window | Window, Fullscreen, Fullscreen, changing the display mode | How the game opens. Alt+Enter switches while you play. |
| **Window scale** | 3 | 1 to 10 | How many times the SNES picture's size the window opens at. Ctrl+Up and Ctrl+Down change it while you play. |
| **Exact window size** | Auto | Auto, or width x height | Auto uses the window scale above. For an exact size, type width x height, such as 1280x960. |
| **Pixel shape** | 4:3 (as on a TV) | 4:3 (as on a TV), 8:7 (square pixels), 1:1 (square picture) | 4:3 stretches the picture the way a TV did. 8:7 keeps every pixel square. |
| **Stretch to fill the window** | Off | Off, On | Fills the whole window whatever its shape, instead of keeping the picture's shape. |
| **Whole-number scaling** | Off | Off, On | Enlarges the picture only by whole steps, so every pixel is the same size. Leaves a border on most screens. |
| **Blurred borders** | Off | Off, On | Fills the space beside the picture with a blurred copy of it instead of black. |
| **Remove sprite flicker** | On | Off, On | The console could draw only so many sprites on a line, so crowded scenes flickered. On draws them all. |
| **Smooth motion** | Off | Off, On | For screens faster than 60 Hz (75, 120, 144, 240 Hz or variable refresh). Draws pictures between the game's frames in which everything has moved part of the way, so walking glides. Nothing is blended. It adds one frame of input lag; set Run-ahead frames to 1 to take it away. Not used together with a shader. |
| **Palette pack** | Off | Off, the packs you added | Other colours for characters and enemies, made by people. Only the picture changes; the game, its saves and achievements do not. None comes with the game: add one below. |

## Filters

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Smooth the picture** | Off | Off, On | Blends pixel edges when the picture is enlarged. Off keeps every pixel sharp. |
| **Shader** | None | None, or any of the shaders below | A look for the picture, such as an old TV or smoother pixel art. Needs the Automatic or OpenGL renderer. |
| **Prepare the shader before the game shows** | On | Off, On | Avoids a stutter in the first seconds when a shader is on. |
| **Blend frames** | Off | Off, On | Mixes each frame with the one before, so flickering effects look see-through as they did on a TV. |
| **Colour filter** | None | None, Protanopia (red), Deuteranopia (green), Tritanopia (blue), Simulate protanopia, Simulate deuteranopia, Simulate tritanopia | Shifts colours that are hard to tell apart with a colour vision deficiency. The simulations show what others see. |
| **Colour filter strength (%)** | 70 | 0 to 100 | How far the colour filter moves colours. 0 leaves them as they are. |

Shaders that come with the game: CRT Soft, LCD Grid, HQ2x, HQ3x, HQ4x, xBRZ, Sharp, Warm Composite, and RetroArch's CRT-Royale, crt-guest-advanced, crt-geom, crt-easymode, ScaleFX and Blargg NTSC.

## GBA version

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Your GBA ROM** | none | a file | Your own Breath of Fire II (USA) GBA ROM. Never copied or changed. |
| **Portrait patch** | none | a file | Without the ROM: GBA Portraits 1.2 by GoodLuckTrying, .ips or zip. |
| **Portraits** | SNES | SNES, GBA | GBA shows the faces of the Game Boy Advance version in the menus and shops. Needs one of the two files above. |
| **Battle screen** | SNES | SNES, GBA | GBA draws battles with the panels, windows and letters of the Game Boy Advance version. Only the picture changes. Needs your GBA ROM. |
| **GBA colours** | Corrected | Corrected, As on the GBA | The pictures were made for the dark GBA screen and look glaring on yours. Corrected softens them. The patch keeps its own colours. |

## Performance

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Renderer** | Automatic | Automatic, OpenGL, Direct3D 11, Direct3D 12, Vulkan, Direct3D 9, Software (no graphics card) | Which graphics system draws the picture. Automatic suits most computers. Shaders need Automatic or OpenGL. |
| **Vertical sync** | On | On, Off, Adaptive | Stops tearing. Adaptive lets a late frame tear rather than stutter, where the graphics driver supports it. |
| **Frame pacing** | Automatic | Automatic, Locked (60 Hz screens), Variable refresh (G-Sync, FreeSync) | How frames meet your monitor. Automatic suits every screen. Locked is for 60 Hz screens. Variable refresh is for G-Sync and FreeSync monitors. |
| **Run-ahead frames** | 0 | 0 to 4 | Cuts this many frames of input lag. 0 is off. Each frame costs more processor time. |
| **Read the controller later in each frame** | Off | Off, On | Waits as long as your computer can afford before each frame, so button presses show sooner. |
| **Read controllers on their own thread** | Off | Off, On | Can shorten input lag a little with some controllers. |
| **No waiting between frames** | Off | Off, On | Only for a screen set to exactly 60 Hz with vertical sync on. On any other screen the game runs at the wrong speed. |
| **Show the frame rate** | Off | Off, On | Shows the frame rate from the start. The Show speed key turns it on and off while you play. |
| **Show the frame time graph** | Off | Off, On | Draws how long each frame takes, for tracking down stutter. |

## Audio

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Sound** | On | Off, On | Off plays the game silently. |
| **Volume (%)** | 100 | 0 to 100 | The game's own volume. Keypad + and - change it in 5% steps while you play. |
| **Stereo or mono** | Stereo | Stereo, Mono | Mono plays the same sound in both ears. |
| **Sample rate** | 32000 Hz (as the SNES) | 32000 Hz (as the SNES), 44100 Hz, 48000 Hz | 32000 Hz is the console's own rate. Try 48000 Hz if your sound device crackles. |
| **Sound buffer** | 512 samples | 256 samples (quickest), 512 samples, 1024 samples, 2048 samples (safest) | Smaller is quicker to react; larger stops crackling on a busy computer. |
| **Music pack after a battle** | Go on where it was | Go on where it was, Start again | What a music pack's song does when the battle is over. |
| **Music while fast-forwarding** | Normal tempo | Normal tempo, Sped up, Mute | Normal tempo keeps music and sounds at their own speed while the game runs faster. A music pack always plays at its own speed. |

## Music

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Use original music** | Off | Off, On | Plays the game's own music and leaves your music pack where it is. |
| **Pack volume** | 100% | 100%, 90%, 80%, 70%, 60%, 50%, 40%, 30%, 20%, 10% | How loud the pack's music is beside the game's own sounds. |

## Reading

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Read text aloud** | Off | Off, On | A Windows voice reads each page of dialogue, battle messages and shop talk. The game never waits for it. |
| **Voice** | the Windows default | the voices installed in Windows | The voices installed in Windows. More can be added in Windows Settings, under Speech. |
| **Voice speed** | Normal | Slow, Normal, Fast, Fastest | How fast the voice reads. |
| **Voice volume** | 100% | 100%, 90%, 80%, 70%, 60%, 50%, 40%, 30%, 20%, 10% | How loud the voice is. |
| **Captions** | Off | Off, On | Shows each page again in large plain capitals at the top of the picture, with or without the voice. |

## Language

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Language** | English | English, Spanish, Portuguese (Brazil), German, English (Ryusui's translation), English (Definitive Edition) | Ryusui's English is installed. The others need your own download: see the Translations and mods page. Each language has its own saves. RetroAchievements work in the original English only. Takes effect the next time the game starts. |

## Input

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Confirm button** | B (Nintendo layout) | B (Nintendo layout), A (Xbox layout) | Which face button confirms on a controller. B (Nintendo layout): the right button confirms and the bottom one cancels, as on a Super Nintendo pad. A (Xbox layout): the bottom button confirms and the right one cancels. It swaps whatever you set for SNES A and B; the keyboard is unchanged. |
| **Play with a controller** | On | Off, On | Off ignores controllers, so only the keyboard plays. Buttons are set on the Controller page. |
| **Which controller** | Any controller | Any controller | Any takes the first one connected. Choose one if the game picks the wrong one. To see a controller here, connect it before opening this launcher. |
| **Play with the keyboard** | On | On, Off | Off stops the keys on the Keyboard page from playing the game. Hotkeys still work. |
| **Open rewind from the controller** | Select + R3 | Select + R3, Select + L3, L3 + R3, None | Buttons held together to open the rewind strip. L3 and R3 are the stick clicks. |
| **Open the in-game settings from the controller** | Select + L | Select + L, Select + L3, L3 + R3, None | Buttons held together to open the settings menu while you play. L3 and R3 are the stick clicks. |
| **Mouse in the game's menus** | Off | Off, On | Point at a menu row, an item, an enemy or a letter and the game's own cursor goes there. Left click chooses, right click goes back, the wheel scrolls. In dialogue, a click turns the page. |
| **Show the mouse pointer** | Automatic | Automatic, Always, Never | Automatic shows it while you move the mouse and for three seconds after. Only counts with the mouse switched on. |

## Hotkeys

| Action | Key | What it does |
|---|---|---|
| **In-game settings** | Escape | Opens the settings menu over the game. |
| **Fast-forward (hold)** | Tab | Hold to run the game faster. |
| **Rewind** | F8 | Opens the rewind strip, to step back a few seconds. |
| **Save-state menu** | F7 | Opens the save-state menu, with a picture of each slot. It loads and saves every slot, also those without a key. |
| **Report a problem** | F9 | Saves one file that shows what went wrong, for you to send. It is also in the in-game settings. |
| **Pause** | Shift+P | Pauses the game. |
| **Pause and dim** | P | Pauses and darkens the picture. |
| **Reset** | Ctrl+R | Restarts the game, like the console's Reset button. |
| **Window or fullscreen** | Alt+Enter | Switches between a window and fullscreen. |
| **Bigger window** | Ctrl+Up | Makes the window one size bigger. |
| **Smaller window** | Ctrl+Down | Makes the window one size smaller. |
| **Volume up** | Keypad + | Raises the volume by 5%. |
| **Volume down** | Keypad - | Lowers the volume by 5%. |
| **Screenshot** | PrintScreen | Saves a picture of the screen. Needs the Automatic or OpenGL renderer. |
| **Show speed** | F | Shows or hides the frame rate. |
| **Picture code test** | R | A developer's test key with no visible effect in this version. Clear it to free the key. |
| **Vertical sync on/off** | none | Switches vertical sync. |
| **Blend frames on/off** | none | Switches frame blending. |
| **Run-ahead frames** | none | Steps through the run-ahead settings. |
| **Save slot 1 to 4** | Shift+F1 to Shift+F4 | Saves the moment into that slot. |
| **Load slot 1 to 4** | F1 to F4 | Loads that slot. |

## RetroAchievements

| Setting | Starts as | Choices | What it does |
|---|---|---|---|
| **Use RetroAchievements** | On | Off, On | The game signs in with the saved token and awards Casual (softcore) achievements while you play. Without a sign-in it does nothing. |
