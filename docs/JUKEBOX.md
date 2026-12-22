# Jukebox

Plays any of the game's 47 songs from your own ROM. It is on the launcher's **Jukebox** page and in the Esc menu
(**Jukebox**). Titles and places are in [MUSIC.md](MUSIC.md).

In the Esc menu, *After a song* chooses in order, shuffle or repeat one. In order and shuffle play a song twice, then
fade to the next. The music stops when the menu closes and the game goes on as if nothing had happened.

## How it works (`src/bof2_jukebox.c`)

A second sound chip, never the game's, is started from the ROM the way the console starts its own: the driver, the
sound effects, the song's instruments and the song. The game is paused and its chip is not touched. Nothing is saved to
disk.

The launcher runs the game's program without a window (`--jukebox`) and plays what it writes: 16-bit stereo on the
standard output. It takes `rate <hz>`, `play <song>`, `stop` and `quit` on the standard input and reports
`{"loop":19,"n":1}` and `{"ended":17}` on the error output. `--jukebox list` prints the songs; `--jukebox <song>` writes
one without the launcher (`--loops`, `--seconds`, `--rate`, `--rom`).

`--render-ui-sounds <folder>` writes the game's cursor, confirm and cancel sounds. The launcher makes them from your ROM once and
uses them for its own buttons. If it cannot, its built-in sounds play.

`tools/sound/check_jukebox.py` checks that every song gives sound, and that the game sounds exactly the same after the
jukebox was used.
