# Music packs (MSU-1)

The game can play recordings in place of its own music. The recordings come as an MSU-1 pack: one `.pcm` file for each
song. No pack is included.

## Use a pack

1. In the launcher, open **Music**. Under *Known packs*, **Open download page** opens a pack's page in your browser.
2. Press **Import ZIP** and choose the file you downloaded, or **Import folder** if you unpacked it.
3. Play.

You rename nothing, patch nothing, and your ROM is not touched. The page then says how many of the 47 songs the pack has, which are missing,
and which files were not used. A missing song plays the original music. **Remove pack** takes the pack out again.

If a pack's files have song names and no numbers, use **Tools > Music pack with song names**.

| Setting | Where | `config.ini` `[Sound]` |
|---|---|---|
| Use original music: keeps the pack but plays the game's own music | launcher Music; Esc, Music and voices | `OriginalMusic` 0, 1 |
| Pack volume | the same | `PackVolume` 0 to 9 for 100% to 10% |
| After a battle: the song goes on where it was, or starts again | launcher Audio; Esc, Music and voices | `AfterBattle` 0, 1 |
| Music while fast-forwarding: normal tempo, sped up, mute | the same | `FastForwardMusic` 0, 1, 2 |

The Esc menu changes them at once. A pack is found when the game starts.

## Known packs

All use the same numbers, set by Cubear's MSU-1 patch.

| Pack | By | Page |
|---|---|---|
| Orchestral music, all 47 tracks in one ZIP (727 MB) | Nolan | [archive.org](https://archive.org/details/breath-of-fire-2-nolan-music) |
| Orchestral PCM pack | JUD6MENT, music by Nolan | [Zeldix](https://www.zeldix.net/t2895-breath-of-fire-2) |
| Remastered songs (older thread) | Craig, looped with JUD6MENT | [Zeldix](https://www.zeldix.net/t2423-breath-of-fire-ii) |

The packs were not downloaded for testing. The checks use made-up packs with the same file names.

## Track list

Track N is the game's song `$10` + N. Files may have any name that ends or starts with the number, such as
`bof2_msu-3.pcm` or `03 - My Home Sweet Home.pcm`. Some packs add tracks 100 to 102; the game never asks for them.

"Where it plays" comes from the game's own tables (songs of the maps at `$C0:AF7E`, of the battles at `$C0:C0F0`), its
event code, and visits to 155 doors. "Story scenes" means the scene code starts it.

| Track | Song | Title | Where it plays |
|---|---|---|---|
| 1 | `$11` | Capcom Logo Jingle | The Capcom logo at power-on |
| 2 | `$12` | A Voice Calling from the Darkness | The prologue |
| 3 | `$13` | My Home Sweet Home | Towns, houses and shops |
| 4 | `$14` | There's Something Here | Caves and dungeons |
| 5 | `$15` | White Wings | Story scenes |
| 6 | `$16` | The Destined Child | The title screen, and story scenes |
| 7 | `$17` | I'll Do It! | Battles |
| 8 | `$18` | Critical Moment | Battles in late places |
| 9 | `$19` | Creeping Shadow | Story scenes |
| 10 | `$1A` | Memories | The search for Yua, and story scenes |
| 11 | `$1B` | Kingdom | The castle with the long halls, and a story scene |
| 12 | `$1C` | Breath of Fire | The world map in the middle of the story, and story scenes |
| 13 | `$1D` | Fly Pudding | The frogs' castle by the water |
| 14 | `$1E` | Please, God | Churches |
| 15 | `$1F` | Our Journey | The world map late in the story, and a story scene |
| 16 | `$20` | Wanderer | The old tower with the water running down it |
| 17 | `$21` | Let Me Sleep So I May Dream | The village of stone pillars |
| 18 | `$22` | Don't Even Think About Dying | Story scenes |
| 19 | `$23` | Daybreak | One room of a dungeon, and story scenes |
| 20 | `$24` | Grab the Tail | Green caves |
| 21 | `$25` | Fishing Max | Not found yet; the title suggests fishing |
| 22 | `$26` | Hide-and-Seek | Some boss battles, and a story scene |
| 23 | `$27` | Century of the Patriarch | A village's houses and shops |
| 24 | `$28` | Clumsy Dance | The town of waterfalls |
| 25 | `$29` | Sandy Slumber | The maze with the watching crowd |
| 26 | `$2A` | Treasures Won | After a won battle |
| 27 | `$2B` | Left Unspoken | Story scenes |
| 28 | `$2C` | Gimme a Chance | A lost battle |
| 29 | `$2D` | God of Decadence | The great church's dungeon, and a story scene |
| 30 | `$2E` | A Whale La-La-La | Asked for by the field program; the title suggests the whale |
| 31 | `$2F` | Coliseum | The arena |
| 32 | `$30` | Crooked Ladder | The dark fortress high up, and a story scene |
| 33 | `$31` | Nightmare | The last dungeon's living caves |
| 34 | `$32` | We're Rangers! | The world map early in the story |
| 35 | `$33` | Cross Counter | Boss battles |
| 36 | `$34` | Lethal Dose | A boss battle |
| 37 | `$35` | Dying Corpse | Three boss battles |
| 38 | `$36` | Pincer Attack | A story scene |
| 39 | `$37` | No Way Out | A story scene |
| 40 | `$38` | No One Knows | A story scene |
| 41 | `$39` | The World is Trembling | Not found yet |
| 42 | `$3A` | Approach | Story scenes |
| 43 | `$3B` | Cold and Dark | The cellar behind the ladder, and a story scene |
| 44 | `$3C` | Clean Hit | Great boss battles |
| 45 | `$3D` | What it Takes to be a Hero | A boss battle, and story scenes |
| 46 | `$3E` | Last Impact | The world map in one part of the story |
| 47 | `$3F` | The Closing of the Dragon's Eye | Not found yet |

Tracks 1, 6 and 40 play once. All others loop.

## How it works (`src/bof2_music.c`)

The game has no MSU-1 support. Two hooks add it, and only when a pack is present:

- `$C0:A3DA`, where a song starts after its data was sent. If the pack has the track, it starts and the sound chip
  gets a silent song, so sound effects still play from the chip.
- `$C0:15D5`, which sends commands to the chip: stop, pause, go on, fade in and out. The track follows them. During a
  fade its volume is read from the chip's own fade counter.

Save states, rewind and the *Use original music* switch are settled at the next frame: the chip and the track are made to
agree with the song the game is playing, whichever way the state was made.

## Fast-forward (`src/bof2_ffaudio.c`)

At normal tempo a second sound chip, copied from the game's when fast-forward starts, plays at normal speed while the
game's own runs fast unheard. It gets the same commands, and is copied again at each new song. A pack's track always
keeps its own speed.

## Checks

`tools/sound/check_music.py` records a run with a pack of pure tones and measures which track is heard, and how loud.
`tools/sound/check_fastforward.py` compares fast-forward sound with the song itself. `launcher/tests` imports made-up packs.
