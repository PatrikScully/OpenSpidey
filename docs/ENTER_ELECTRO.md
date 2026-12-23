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

## Levels, saves and tests

The level table, the course table and the new object types, trigger commands
and script commands are in `platform/sm2_*.cpp`. Addresses in the comments are
from the PS1 program. Each level names the next one in its `.trg` file. After
`e6m4` the game shows the credits level `cred` and goes back to the menu.

Saves are in `save/SPIDRMN2.DAT`, the first game uses `SPIDRMAN.DAT`.

| Variable | Meaning |
| --- | --- |
| `SPIDEY_LEVEL=e1m0_t` | start this level without the menus |
| `SPIDEY_TRACE_TRIG=1` | print the trigger commands to stderr |

The game stops with a message when `CD.HED`, `CD.WAD` or the first game's
`data.pkr` is missing, or when the index does not fit the archive.

The log has one `SM2:` line for each code module, object type or command that
is not implemented. These are still missing:

- bosses: Shocker, Sandman (e3m3, e5m6), Hammerhead, Lizard, Electro and Hyper
  Electro, and the samurai of e6m1
- the bomb of e2m1, the plane of e2m3, the chase bar of e3m0, the searchlights
  of e3m1
- sentries, terminals, smoke, the thermostat and the water pumps of the e5 and
  e6 levels
- the taser and ice webs
- object 421 of e5m5, the laser that follows the player
- trigger commands 225, 226, 237, 240, 241, 242 and 306, they are only stepped
  over
- the costume names of the second game, the costume list still shows the ones
  of the first game
- the list of records for the challenges

The story cannot be played past `e1m4` until the Shocker is done.
