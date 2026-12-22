# Application icon

Original artwork, drawn in code by `launcher/KeyArt.cs`. No game art or logos. `bof2-game.ico` is the same file as
`launcher/companion.ico`; to draw it again, run `dotnet run -c Release -- draw <folder>` in `launcher/tests` and copy
`companion.ico` to both places.

`bof2-game.rc.in` puts the icon and the version (from `VERSION`) into the game's exe.
