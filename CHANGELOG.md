# Changes

## 0.4.4

Every fix here is by [g8x0](https://github.com/g8x0). Thank you!

- **Fixed: a translation could stop for good at its first start** with "Failure! Did you patch it correctly?" ("Falhou!! Aplicou patch corretamente?" in
  Portuguese), although the patch was right. It happened in Ryusui's English, German and Portuguese when the randomizer, **Uncapped damage** or
  one of the switches on the Definitive page that change the game's data was on. If you
  are stuck there, just start the game again: nothing has to be switched off or installed anew.
- **Fixed: no sound device, no game.** If no audio device could be opened, the window went black and closed again. Now the game plays on without sound
  and says so.
- **Android: when the game cannot start, the Companion says why,** instead of only "Game closed".
- **Android: an unfolded phone held upright** shows the game over the whole width of its screen, with the controls below. A 4:3 tablet held upright does
  too. If you moved the buttons there, that layout stays with the narrow screen, and the wide one has its own. Not tried on a real foldable yet.
- **Fixed:** a joystick or other device the game cannot use, listed first, no longer takes the place of your gamepad.
- **Fixed on Windows:** lines in the log no longer overwrite each other, so problem reports are complete.

## 0.4.3

- **New switch: Better Holy Scarf and Collar,** on the Gameplay page. The Holy Scarf (HolySF) really halves random battles and the Collar really doubles
  them, whoever in the party wears them. In the original they do work, but so little that many players think they are broken: about a quarter fewer
  and a third more, and only on the member who walks in front. Off until you turn it on. Not in the Definitive Edition, which has its own code there.
- **Smoke** has had a switch of its own for a while: **Smoke stops battles,** on the Definitive page, for 128 steps without a single random battle.
- **Clearer descriptions** now says what the Collar does: you meet more enemies. The original only asks "It has strange powers?"
- **Fixed:** with **Stronger gear effects** on, the clearer descriptions left out DreamBR's line, "Halves AP costs".

## 0.4.2

- **Report a problem.** When something looks wrong, press **F9** or pick **Report a problem** in the in-game settings, and say what it is. The game saves
  one zip with your words, a picture, the last seconds of play and a save state, so the bug can be seen exactly as you saw it. Attach it to an issue on
  GitHub. It never holds your ROM and nothing is ever sent by itself, but anyone can download what is attached to an issue.
- **Record for reports** keeps those last seconds in memory. It is on; the switch is in the in-game settings and on the Companion's **Game** page. If your
  settings already use F9 for something else, it stays with that.
- **Whole-number scaling is in the in-game settings too,** on the **Picture** page. It makes every pixel the same size.
- **Fixed on Linux:** the game, started from inside another AppImage, could look for its settings beside that one.

## 0.4.1

- **Linux AppImage: languages, patches and settings work.** The game that the Companion started ignored every choice made there and played the plain
  original, because the AppImage told it to look for its settings beside the AppImage file. It also saved there. The Companion now brings those saves
  along the first time it starts; the old ones stay where they are. The zip never had this. (Issue 6)
- **The well under Capitan no longer gets stuck.** After Ray's magic, running out with the **Run** setting was quicker than Ray himself, so the story stopped:
  no thanks, and the picture shook everywhere. If your game is stuck like that, load it (outside that last cave) and the story goes on by itself. (Issue 8)
- **New cheat: Max stats,** on the Gameplay page. Everyone in the party has the highest attack, defence, agility, wisdom and luck. HP and AP stay as they
  are. Off gives your own stats back, with every level gained meanwhile. (Issue 7)
- **Back buttons of Android handhelds can be used.** On the **Controllers** page, pick what you want and press the back button: a game button,
  Change party, or one of the new shortcuts. They are shown as C and Z, on an AYN Odin 3 as M1 and M2. Not tried on a real handheld yet, so please
  say how it goes.
- **More controller shortcuts, on every system:** fast-forward, rewind, the in-game settings, the save-state list, and saving and loading slot 1 can
  each have a button, or two held together. They have none until you pick one, and Select+L, Select+R and Select+R3 still work.
- **Saving or loading a state with a key or button says how it went,** such as "Slot 01 saved" or "Slot 01 empty".
- **The Companion moved to the Companion Launcher kit 0.20.0.** A button that your connected controller does not have is now named in the list instead of
  "Not bound", and the DualSense Edge and Switch 2 Pro no longer show four back buttons instead of two.

## 0.4.0

- **Widescreen in caves:** after a battle in a mostly black cave such as Mt. Rocko, the wide sides could be drawn too high or too low until you
  left the map, so walls and chests were cut at the edges of the middle picture. They fit again.
- **Widescreen, smaller things:** the sides stay on during the earthquake on the world map after Trout; no strip of stone, black or
  clearing in the forest beside three of the township's looks; no green bars beside the whale's throat; the forest at W-Cape reaches the
  edge from the first picture on; nothing drifts past beside "THE END". All of these were found by the robot player, which now plays the story.
- **Widescreen, six battle backgrounds:** the sides now go on properly in the cellar fights (the cockroach, the gold fly, Kuwadora) and three
  other backgrounds. Walls, ledges and floors there used to break off in straight blocks.
- **Widescreen in the last chapter and the ending:** the run over the bridge before the last fight had pieces of the wrong picture at the side
  and even in the middle; the bridge goes on properly now. When the township comes down in the ending, the hill and the sky fill the whole width.
- **Widescreen in battle, eight places redrawn:** the church gate, the courtyard wall, the ruined house, the water below the cliff, the hall with the carpet, the
  factory, the corn field and the cliff no longer have pieces cut off at the sides.
- **Widescreen at the Colosseum:** no more black box beside the building.
- **Widescreen, two more:** the forest around the inn in the woods reaches the left edge, and no slices of stone blocks lie on the floor in the
  fights in the brick hall.
- **Widescreen at Highfort:** no second tower in the water beside the island, no loose castle pieces beside the broken bridge, and the castle
  no longer disappears when you stand on the far side of it.
- **Music packs no longer make the game wait for the disk.** Each track was opened and read while the game stood still for it, so a slow or
  sleeping disk, a virus scanner or a synced folder could stop the picture, mostly when a battle began. Tracks are now read in the
  background. This may be the freeze from issue 5; that is not confirmed yet.
- **Many more options work in the translations.** Ryusui's English, German and Portuguese now also have the Field Guide, enemy HP, battle
  speed, stats and timer, smooth motion, the sorted bag, the randomizer and the switches of the **Definitive** page, such as **Fusion lasts**.
  They were off there because nobody had tested them.
- **An obvious way back from a translation:** **Original English** is now the first button on **Translations and mods**, and every page with
  greyed-out settings names it. The translation stays added.
- **Android: picture filters.** The launcher's Filters page and the in-game settings now have the same shaders as Windows: **crt soft** for an
  old TV, LCD, sharp pixels, HQx and xBRZ. New, and not tried on a real phone yet: if one looks wrong or is slow, please say which phone and
  which filter. Asked for in issue 3.
- **Ryusui's English, German and the Definitive Edition:** no more solid block after an enemy's name when you choose a target. It was the
  port's, not the translations'.
- **Enemy HP numbers in Ryusui's English:** they turned into bits of letters after the first target was chosen. They stay numbers now.
- **Enemy HP in the fight on the rafts:** the bar is whole; half of it was hidden behind the enemy's raft. In widescreen, the start of
  that fight no longer shows smeared stripes at the sides.
- **German translation in widescreen:** no more stray pieces of rock beside its see-through battle box. The sides are black there, as beside
  every other box.
- **The Companion moved to the Companion Launcher kit 0.19.0.** Greyed-out settings now also explain themselves to a screen reader and a
  controller, and there is a **Credits** page.

## 0.3.3

- **Ryusui's English translation comes installed.** Nothing to download any more: one button on the new
  **Translations and mods** page switches it on, and the same button switches it off. The original English stays the default. It ships unchanged with its
  readme, as the readme allows.
- **The whole Definitive Edition, as an option.** ThegreatBen's hack 2.3 now runs here as it is, with its new script, its
  music and Patty's return, together with widescreen, save states, rewind, text speed, random battle and experience rates, and music packs. Download it once from
  its own page and leave it packed: the button on **Translations and mods** finds it, adds it and switches it on and off. The Definitive switches for the
  original story are still there. It has its own saves.
- **A new launcher page, Translations and mods,** second in the menu: what is supported, one button for each, and a list of what goes
  together, with a button that checks your own settings.
- **What does not go together is greyed out and says why,** on every page of the launcher and in the Esc menu: for example the randomizer
  with a translation, achievements with the randomizer, or a shader with smooth motion. Your setting is kept for when it works again, and the
  Play page names what is on hold.
- The README starts with **Is it supported?** and **What works together**.
- The Companion reads `.7z` downloads, on Android too.
- In a translation, the achievements line of the Esc menu no longer runs out of the picture.

## 0.3.2

- **Android: choosing your ROM no longer closes the app.** Every Android version until now did that on every phone, so
  nobody could start the game. Reported by thabans and MrYoso, thank you.
- **Android: a problem report.** After a crash, **Tools**, **Problem report** opens your phone's share menu with the last
  error, the end of the game's log and the device model. Nothing is sent by itself. An unexpected error in the Companion now
  shows a message instead of closing it.
- **Widescreen with Ryusui's, the Portuguese and the German translation: the picture beside a text window.** With the
  window set to **Opaque** the sides went black there, and in a dark place the window's blue ran across the whole screen.
  Reported by slayzerhiryu-design, thank you.
- **Android: a START button on the opening and the title.** It was only in the **…** panel. Ryusui's translation waits for
  Start and accepts nothing else, so on a phone it looked frozen. In the original game, tapping the picture works too, and so
  does a mouse click on a computer.
- **Ryusui's English translation with one button.** The Companion has a new card on its **Tools** page: it finds the download
  in your Downloads folder, adds it and switches the game to it, or opens the download page when you don't have it yet. On
  Android it is two buttons. The translation itself is still your own download; it is not in this release.
- It is now called **English (Ryusui)** in the launcher and in the game, and the README and `docs/LANGUAGES.md` say step by
  step how to add it.

## 0.3.1

- **Linux and Steam Deck.** The same game and the same Companion, as one AppImage or as a zip, with nothing to install. It
  is new: it starts on five distributions in our tests, but we have not played it on a real Linux PC or a Steam Deck, so
  please report what goes wrong. See `docs/LINUX.md`.
- Windows and Android are the same as 0.3.0.

## 0.3.0

- **Android.** The same game and the same Companion as an app, with touch controls that change with what you are doing.
  It is new and has not been run on a phone by us yet, so please report what goes wrong. See `docs/ANDROID.md`.
- Widescreen battles: the ground reaches the edges of a 32:9 screen everywhere. Spells and breath attacks go on into the
  sides instead of stopping in a straight line, an earthquake shakes the sides too, and the opening of a battle starts at
  the edges of the whole screen.
- Widescreen outdoors: grass, water, forest and rock no longer end in a straight line on about twenty more maps. The burnt
  fields late in the story are wide now. A room with a sliding part is no longer cut off at the right.
- Widescreen: no more half chests and floating chests in the sides.
- Item shops with "Compare gear in shops" on: "Own" and "Stored" are readable.
- Field Guide: opening it at a bad moment can no longer go wrong.

## 0.2.5

- Widescreen, dark cave with a circle of light around the party: a piece of the circle no longer shows at the far left and right.
- Widescreen battles on a cliff or a castle bridge, where flying enemies carry the fight to another height: the sides follow
  the view all the way instead of turning into flat sky. Grounds that crack, burn or dry out during a fight have matching
  sides too.
- Widescreen: the sides no longer flash black when the screen shakes, for example while a rock rolls down.
- Compare gear in shops: works in every shop that sells gear, also those that showed only "Own". Item shops that sell
  accessories show the list beside the picture. "Own" no longer covers a portrait.
- The equip page says "same" when a thing changes no number, such as a fishing rod. (With "Compare gear in shops" on.)
- Change party: when the party screen cannot open yet, a message says why.

## 0.2.4

- Places with lit and dark areas, such as the night grass field near the start: the black strip on the right side in
  widescreen is gone, and so are the fine vertical lines over the whole picture. The dark parts are no longer too dark.

## 0.2.3

- New snesrecomp engine.
- Save-state keys are now the same as in the other ports: F1 to F4 load slots 1 to 4, Shift+F1 to Shift+F4 save them, F7
  opens the list with all twelve slots, F8 opens rewind. Your settings move over once; keys you chose yourself stay.
- Save states from earlier versions still load. The game converts them when it starts and keeps the originals.
- A hotkey with Alt, Ctrl or Shift no longer also presses the game button on its key.

## 0.2.2

- Definitive names: gear has a small sign for its kind in front (sword, dagger, bow, claws, staff, ring, whip, armor,
  clothes, helmet, shield, gloves), in the bag, equipment, shops, battles and messages. The names got room for fuller words.
  Read aloud, the randomizer and Archipelago say the kind in words.

## 0.2.1

- Battle speed, 2x to 4x: attacks, spells and enemy turns play out faster. Menus, messages and the music keep their speed.
  In the Companion and in the Esc menu, off at first.

## 0.2.0

Everything new is off until you turn it on, except the first and the last three points.

- Widescreen battles: the ground now joins up at the sides in all battle grounds. Walls, rims
  and rivers go on at their own angle, with the ground's own tiles.
- Random battles, experience and zenny up to 16 times.
- Field Guide (M, or R3): maps of where you have been, the world map, a monster book, shaman and town help, your own
  notes and a map window. Off until you turn it on.
- Music packs (MSU-1): choose a downloaded pack in the Companion and play.
- Jukebox with all 47 songs, in the Companion and in the Esc menu.
- Dialogue, shop talk and battle messages read aloud by a Windows voice, and large captions.
- Fast-forward keeps the music at its normal speed. You can also have it sped up or muted.
- A Definitive page: rules, numbers and names of the Definitive Edition hack as switches on the original game, shared
  experience, changing the party while you walk, damage up to 9999, and playing on after the ending (docs/DEFINITIVE.md).
- Enemy HP on the battle screen, as a bar or with numbers.
- Shops show what a piece of gear changes and how many you own. Item and spell descriptions give numbers, and the bag
  can keep itself in order.
- From your own Game Boy Advance version: its portraits, and its battle windows and enemy names.
- Translations from your own patch file: Spanish, Brazilian Portuguese, German and a new English one. Each keeps its own
  saves.
- Randomizer: chests, dressers, sunken chests, shops and enemy drops, by seed. Each seed keeps its own saves.
- Archipelago multiworld: join a room from the Companion; the client is in the game.
- The mouse works in the game's own menus, shops and battles: point, click, scroll. Off until you turn it on.
- Smooth motion for screens faster than 60 Hz: walking and scrolling glide, with nothing blended.
- Palette packs: other colours for characters, enemies and dragons, made by people. None comes with the game.
- Lifetime stats, and a speedrun timer with splits.
- Releasing Fast-forward no longer leaves the game uneven for a moment.
- The settings for HD Mode 7 are gone: this game never uses it.
- Loading an old save state no longer replaces newer saves made at a Dragon God statue.

## 0.1.1

- The logo, in the launcher and on the project page. The launcher's colours now match it.
- New icons for the game and for the Companion. They are no longer the same, so you can tell them apart in the taskbar.

## 0.1.0

The first release: Breath of Fire II (USA) as a native Windows program, played from your own ROM.

- It plays as the original, except that a crash at the weapon shop is fixed. That can be switched off.
- Widescreen for the field, the world map and battles: 16:9, 21:9, 32:9 or fitted to the screen.
- Slowdown in busy battles can be removed.
- Text speed, running, random battles on, off or at another rate, experience and zenny multipliers.
- Reduced flashing and still pictures instead of wavy ones.
- Breath of Fire II Companion, the launcher: settings, controllers, saves, updates.
- In-game settings: Esc, or Select+L on a controller.
- Switches for bugs of the original game: crash fixes are on, fixes that change battles or stats are off (docs/FIXES.md).
- Save states in ten slots, rewind, fast-forward, screenshots, resume on start.
- Statue saves reach the disk within a second, so a crash or a power cut does not lose them.
- Fourteen shaders, colour-blind filters, pixel shape, blurred borders, frame pacing for variable refresh screens.
- RetroAchievements in Casual mode, with sign-in in the launcher and in the game.
