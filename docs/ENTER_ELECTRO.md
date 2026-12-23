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
