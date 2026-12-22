# Read aloud and captions

A Windows voice can read dialogue, questions with their choices, shop talk and battle messages. Captions show the same
page again in large plain capitals at the top of the picture. Either works without the other. Both are off at first.

Rows: launcher **Reading**; Esc menu, **Music and voices**. They apply at once.

| Setting | `config.ini` `[Sound]` |
|---|---|
| Read text aloud | `ReadAloud` 0, 1 |
| Voice: every voice installed in Windows, old and new | `Voice`, the voice's name in Windows; empty for the default |
| Voice speed: slow, normal, fast, fastest | `VoiceSpeed` 0 to 3 |
| Voice volume | `VoiceVolume` 0 to 9 for 100% to 10% |
| Captions | `Captions` 0, 1 |

Only in the original English: in a translation both are off, because its letters are not known to the reader.

A page is read when it is complete, so all text speeds read the same. A new page cuts off the one before. The game never waits
for the voice. Lists in menus (items, spells, status) are drawn by other code and are not read.

## How it works (`src/bof2_tts.c`)

One text engine writes all of this text. Hooks at `$C0:75CD` (a letter) and `$C0:7581` (a control code) copy each page;
they are active only while one of the two options is on, and change nothing in the game.

`tools/sound/check_read.py` reads one conversation, one shop and one battle at each text speed and writes the voice to files.
`tools/route/lua/check_sound_off.lua` checks that the game's memory is the same with the options on and off.
