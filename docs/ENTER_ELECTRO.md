# Spider-Man 2: Enter Electro

OpenSpidey can run the second game on the same engine. This is experimental.
Enter Electro only came out for PlayStation. Its level, model and script
formats are the ones the PC game uses. Its own enemies, bosses, menus and
script commands have to be decompiled from the PS1 program.

No file from the disc is ever part of this repository or a release. Setup
reads the user's own disc image.

## Install layout

Setup imports the BIN/CUE image into `games/sm2` in the user data folder:

| Path | Content |
| --- | --- |
| `SLES_036.23`, `SYSTEM.CNF` | PS1 program, plain file data |
| `CD.HED`, `CD.WAD` | asset archive, plain file data |
| `COMPILED.XA` | voices and music, raw 2352 byte sectors |
| `CINEMAS/*.STR`, `HEADLINE/*.STR` | movies, raw 2352 byte sectors |
| `save/` | saves, never replaced by an import |
| `.openspidey-assets.json` | manifest: format version, source, hashes |

Names are upper case. `SPIDER.WAV` is not installed. Movies and voices need
raw sectors because their Mode 2 Form 2 sectors hold 2324 bytes of data.
A 2048 byte ISO loses part of it, so setup only accepts BIN/CUE for this game.

`CD.HED` is a list of `{name, zero padded to 4 bytes; u32 offset; u32 size}`,
ended by a 0xFF byte. Offsets point into `CD.WAD`.

## How the game is started

The process runs with the `games/sm2` folder as its game folder and:

| Variable | Meaning |
| --- | --- |
| `SPIDEY_GAME=sm2` | run Enter Electro |
| `SPIDEY_BASE_DIR` | folder of the installed first game |
| `SPIDEY_EXE` | `SpideyPC.exe` in that folder |

The engine still takes its data tables, fonts and some shared assets from the
first game, so both games have to be installed for now. In SM2 mode a file is
looked up in `CD.WAD` first, then in the first game's `data.pkr`.

The first game must behave exactly as before when `SPIDEY_GAME` is not set.
Code for the second game checks `PLAT_IS_SM2` (`platform/game_id.h`) inside
`#ifdef SPIDEY_STANDALONE`.

## Movies

`platform/sm2_movie.cpp` decides which movie plays when. It follows the PS1
program `SLES_036.23`. The movie table there has 13 headlines (0x800A439C) and
26 cinemas (0x800A4508).

| When | Movie |
| --- | --- |
| start of the game | `ATVINTRO`, then `VVINTRO` |
| demo loop of the shell, level name `hello` | `HELLO` |
| script command RunCinema 1 | `E1M0` (`HL_E1M0` follows in the table, but is not on the disc) |
| RunCinema 2, 4, 5, 6 | headline and movie of `E2M1`, `E4M1`, `E5M1`, `E6M1` |
| RunCinema 3 | `HL_E3M1` |
| RunCinema 8 | `HELLO` |
| RunCinema 7, 14, 15, 16, 17 | `E1M1`, `E1M3`, `E1M4`, `E2M2`, `E2M3` |
| RunCinema 20, 21, 24, 26, 29, 30 | `E3M3`, `E4M2`, `E5M4`, `E5M6`, `E6M4`, `E6M4END` |
| level finished, next is e2m1, e3m0, e4m1, e5m1, e5m5 | `E1M4END`, `E2M3END`, `E3M3END`, `E4M2END`, `E5M4END` |
| level finished, next is e6m1 | `E5M6END1`, `E5M6END2` |
| game finished (next is e6m5) | `HL_E6M5`, `E6M4END` |
| player died in e1m4, e2m3, e3m3, e4m2, e5m4, e6m4 | headline of that level |

The scripts also use other RunCinema numbers. The program has no movie for
them. A headline stays on screen until a button is pressed. When the first
movie of a pair is skipped, the second one does not play.

`GameFMV_PlayMovie` takes the cinema number (0 to 25), or 0x80 plus the
headline number. Size, length and speed come from the STR sector headers. The
shown headlines are kept in `gSm2HeadlinesSeen`, which is not saved yet.

## Sound

Everything here was read from `SLES_036.23`. Code: `platform/sm2_audio.cpp`.

- Sound effects: `sfx.vab` is the global bank, `<level>.vab` the level bank.
  `<level>.sfx` maps the sound ids to a program and a tone. The table for the
  global bank is inside the program at 0x800A85E4. The volume, pan and pitch
  follow the PS1 code, not the PC formulas.
- Voices and long music: `COMPILED.XA` has 16 channels in 51 groups. The first
  block of a group is in a table at 0x800A47F8, the length of every track at
  0x800A48C4, -1 means no track. A block has 16 sectors, one per channel. All
  815 tracks are mono, 37800 Hz.
- The XA decoder is built in. It needs no other process and no temporary file.
- Bank music (sounds 4, 5, 300 to 306 and 503) has its own volume on the PS1.
  The PC menu has no slider for it, so it uses the music slider.
- Not done: the attack of the two looped sounds in `sfx.vab`, and reverb. A
  paused sound moves on at 100 samples per second instead of standing still.

## Player, webs and thugs

Read from `SLES_036.23` and its code modules. The PS1 address is in the comment
of each function.

| File | Content |
| --- | --- |
| `platform/sm2_player.cpp` | target lock, air shots, taser darts, electric suit, attack tables, costume powers |
| `platform/sm2_specweb.cpp` | taser and ice webs, darts, domes |
| `platform/sm2_object.cpp` | objects that can be pulled, thrown and bounced |
| `platform/sm2_thugmove.cpp` | cover, machine gun, speech and numbers of the thugs |

- Up and web in the air fires a ball of web.
- The PS1 locks a target with L2. The PC game has no key for it, so it is T,
  the middle mouse button or a click on a stick. A key that the player gave to
  another action keeps that action.
- The sine table of the PC port is 0.14 percent off. In SM2 mode the exact
  table of the PS1 is used. Without it the first swing of e3m0 is too short.
- See-through faces use the four blends of the PS1.
- Not from the original: when a scene leaves Spider-Man over a deep drop, he is
  put where the skipped scene puts him.
- Not done: the script commands 224, 230, 231, 232, 238, 239 and 244. No level
  on the disc uses them.
