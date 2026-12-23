# Languages

English is the game's own language and the default. Other languages come from fan translations you download yourself:
nothing translated ships with this project.

## Ryusui's English translation, step by step

It is optional, and it is not in the download of this game: you get it from its own page, and the Companion does the rest.

1. **Use your plain, unpatched USA ROM.** Don't patch it yourself: the game does that in memory. A ROM that is already
   patched is refused, so choose the original one on the **Game** page.
2. In the Companion open **Tools** and press **Open** beside **Ryusui's English translation**. If you don't have the
   translation yet, its [download page](https://www.romhacking.net/translations/1384/) opens. Download version **1.2b**; the file
   is `bof2v1.2b.zip`. Leave it zipped.
3. Press the same button again. It finds the zip in your **Downloads** folder, adds it and sets the language to
   **English (Ryusui)**. On Android press **2. add it** and pick the zip.
4. Press **Play**. The very first start shows a black screen, *First Startup*, that counts for about half a minute. When it
   says *Press Start Button*, press **Start**: Enter on a keyboard, Start on a controller, the **START** button on Android.

**By hand**, or when the zip is somewhere else: on the **Language** page press **Browse…** at **Add from a .zip**, pick the zip, and
set **Language** to **English (Ryusui)** at the top. The other translations are added this way too.

| It says or does | What to do |
|---|---|
| "The game does not know this patch" or "This zip holds no translation patch the game knows" | It is another version, or made for the Japanese ROM. Get 1.2b |
| "Choose your Breath of Fire II (USA) ROM…" | The chosen ROM is missing, already patched, or not the USA one |
| The game is still in the old English | The language was not switched, or the game was still running. Close it, set **Language** on the Language page, then start it again |
| Your save is gone | It is safe. Each language has its own saves; a game started in the old English stays there |
| It stands on a black screen with text | That is the first-start check. Wait for *Press Start Button*, then press Start |

While you play in it, these are off: RetroAchievements, the randomizer, Archipelago, enemy HP, shop comparison, reading aloud and
the GBA look. Widescreen, save states, rewind, text speed, battle and experience settings, fixes and music packs work.
Running is the translation's own: hold **B**. The [whole list](#what-works-in-which-language) is below.

## For players

1. Download the translation from the page in the table. You do not patch your ROM.
2. In the Companion open **Language**. For an `.ips` or `.bps` file press **Add translation patch…**; for a `.zip` choose
   it at **Add from a .zip**. The Companion checks the patch against your ROM, says which translation it is and puts it in
   the `languages` folder beside the game. Putting the `.ips` or `.bps` there by hand works too.
3. Choose the language there, or in the in-game settings (Esc): GAME, LANGUAGE. It takes effect the next time the game
   starts.

The patch is applied in memory each time the game starts. Your ROM file is never changed. Without a matching patch the
game plays in English and says so.

- **Saves:** each language has its own saves and save states, in `saves/<code>/`. English stays in `saves/`.
- **RetroAchievements** are for the original English game. In another language they are off, and the menu says why.

| Code | Language | Translation | Where its authors or the community publish it |
|---|---|---|---|
| `es` | Spanish | Vegetal Translations (Vegetal Gibber and CHRoNo), v1.2 | [romhacking.net 3241](https://www.romhacking.net/translations/3241/) |
| `en-ryusui` | English, a new translation: **English (Ryusui)** | Ryusui (Watercrown Productions) and d4s, v1.2b | [watercrown.info](https://watercrown.info/category/breath-of-fire-2/), [romhacking.net 1384](https://www.romhacking.net/translations/1384/) |
| `pt-BR` | Portuguese (Brazil) | Dindo, denim, Taihen, Saty and Venom Snake, v1.01, based on Ryusui and d4s | [romhacking.net.br](https://www.romhacking.net.br/index.php?topic=2636.0) |
| `de` | German | Team BOF2 (d4s, Bredator, Reaper84; tests Flobo, Hydr0x), v1.0 | [Zophar's Domain](https://www.zophar.net/translations/snes/german/breath-of-fire-ii.html) |

Only these versions work. A patch is recognised by what it makes from your ROM, not by its name, and is tried for a ROM
without and with a 512-byte copier header. Read the readme that comes with each patch.

### What works in which language

Spanish changes only text, tables and the font. Every option works as in English, but for reading aloud and captions: those
know only the letters of the English font, so they are off in every other language.

The other three have their own text engine, start-up and pictures. They check the ROM once at the first start (Portuguese
does not), show their own opening, which Start skips, and have their own dash: hold B. Options there:

| Option | In the three with their own code |
|---|---|
| Text speed, random battles, experience, zenny, confirm button | yes |
| Fixes | yes, all of them |
| Widescreen | yes. The German world map is a tilted picture of its own and stays 4:3 |
| Reduce flashing, wave effects, picture, shaders, rewind, save states, fast-forward | yes |
| Music packs, fast-forward music, jukebox | yes |
| Read text aloud, captions | no: English only |
| Run | no: the translation's own dash is there. The row is dimmed and says so |
| Smooth battles | yes |
| Randomizer, Archipelago | no: off there, with a message. In a text-only translation (Spanish) they are allowed |
| Enemy HP, shop and menu information, sorted bag, GBA portraits and battle screen | no: they read the original game's memory and tables |
| Options newer than this table | off and dimmed until they are checked there |

## How it works (`src/bof2_lang.c`)

At start, before the machine exists, the patch is applied to the ROM image in memory (`prepare_rom`). The result must have
the SHA-256 pinned in `kLangs`; anything else is ignored.

- **Text only (Spanish).** 200,737 bytes differ and none of them is code, so nothing had to be left out and the compiled
  code stays in use. 25 of 7,555 compiled bodies go to the interpreter with any changed image, because they were generated
  with a check of the whole ROM.
- **Own code (the other three).** 4 MB images with other start and interrupt addresses. The whole game runs in
  snesrecomp's interpreter, never as compiled code: we do not compile a translation's code.

For features: `Bof2StockCode()` answers "is this the game's own code?". `Bof2Arm` refuses a hook when the 16 bytes on either
side of it differ from the original's, and says so in the log. An option is held at the original in an own-code language
until its key is in `kProven`, so a new option is off there until somebody has checked it. `Bof2RomEditStart` takes the
loaded image as the original, so data edits start from the translation.

## Checks

`tools/route/check_lang.py --patches DIR` starts each language and checks the image, the saves, the achievements message
and that English is unchanged. The route (`tools/route/README.md`) with `0_own_intro.lua` in front plays the own-code
languages. `BOF2_LANG=<code>` picks a language in a test build, `BOF2_LANG_ALL=1` lets every option through to try it.

What was run on 22 December 2026:

| Check | Spanish | English (Ryusui) | Portuguese | German |
|---|---|---|---|---|
| Route from power-on to a save, and loading it | pass | pass | pass | pass |
| Talk, menus, shop and battle looked at | 4:3, 32:9 | 4:3, 32:9 | 4:3, 32:9 | 4:3, 32:9 |
| `text_pages`: pages at Fast and Instant against Original | 28, 0 differ | 20, 0 differ | 20, 0 differ | 20, 0 differ |
| `check_rewards`, `check_battles` | pass | pass | pass | pass |
| `check_run` | pass | off there | off there | off there |
| `check_fixes` | same code as English | pass | same battle code as Ryusui | pass |
| `check_magic`: frames over the flash limit, off and on | same code as English | 267, 0 | not run | 309, 0 |
| `tools/widescreen/check.py` | not run | 315 maps, 64 grounds | 9 maps, 5 grounds | 9 maps, 5 grounds |
| `check_music.py`, `check_fastforward.py` | pass | pass | not run | pass |

Smooth battles, late frames over 12 fights, off and on: 338 and 97 (Ryusui), 445 and 131 (German).

`text_pages.lua` saves a picture of every page at one text speed; `tools/route/text_pages.py` compares two such sets.
