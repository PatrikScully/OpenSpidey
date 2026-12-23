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
