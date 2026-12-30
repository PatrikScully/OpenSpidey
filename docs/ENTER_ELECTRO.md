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

Levels are drawn 60 times per second, but the logic runs 30 times
(`platform/interp.h`). Every second picture is a half picture between two
steps. Drawing it must not change anything that the logic reads. Check every
Enter Electro class that draws by itself (panels, bars, lightning, lasers,
rings, domes): no timers, random numbers or state changes in the draw code
when `Interp_Half()` is true. `SPIDEY_FIXED_STEP=1` with `SPIDEY_TRACE_STATE`
must give the same game state with `SPIDEY_FPS=30` and with 60.

## In the browser

The browser version runs it too, see [WEB_PORT.md](WEB_PORT.md). Movies and voices
are converted when the image is built, so `sm2_movie_str.cpp` is not used
there and `platform/web/web_media.cpp` plays them. All 24 story levels started and
ran for a few seconds in Chromium. Nobody has played it to the end there.

## Sky

The PS1 game clears the picture to black: `SetSkyColor` is 0 in nearly every
level. The painted sky ends 7 to 15 degrees below the horizon and many skylines
are painted black at the foot. So the black below the edge is in the original.

On the outdoor levels the port goes on with the color of the sky below that
edge, and the foot of the buildings fades into it. `platform/sm2_sky.cpp` has
the colors, angles and heights of each level, the drawing is in
`platform/sdl3/effects.cpp`. `SPIDEY_HAZE=0` shows the black of the original.

- Levels with a street or a yard have no mist on the ground, only the sky.
- The mist of a level has one height. Buildings that end above it are in
  `gHighFeet` in `sm2_sky.cpp` and get it higher up. Scripts can place a model
  a second time at another height, so check the `.trg` positions too.
- The training and challenge rooms stay black, they are a computer room.
- `e4m2` has a sky color of its own. `e4m1` is indoors.
- No level shadows: they are painted into the roofs already.

## The road of the bridge in E1M2

The bridge has towers, cables and hangers, but the disc has no road for it. The
PS1 hid that in the dark. The port adds one of its own, it is not in the
original: `platform/sm2_bridge.cpp`. `SPIDEY_BRIDGE_ROAD=0` leaves it out.

- It uses textures that the level loads anyway and is drawn after the platform
  objects, from any distance. `SPIDEY_FULL_MAP=0` hides it too.
- It is solid. `Sm2_BridgeLine` answers the line tests of the game with the same
  shape, so the player, the camera and the webs treat it like a roof. Beside the
  bridge the planes below still start the level again.
- Behind the towers the two roads come together, because the buildings in the
  east leave less room, and go down into the mist. There the road meets the
  planes, so walking on into the mist starts the level again.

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

### The Thor ending

The newspaper in the normal ending says that Thor saved Manhattan, but the game
never shows it. Activision had the missing scene on its website in 2001. It was
lost until September 2025. It is on no known disc, also not in the known
versions from before the release.

With the setting "Thor ending" it plays right after the last fight, before
`HL_E6M5` and `E6M4END`. It is off by default. The project does not include the
file:

- QuickTime (SVQ1, IMA ADPCM), 240 x 180, 15 fps, 76 seconds, 4717862 bytes
- SHA-256 `ccff5149533e91a43f416c70b7fc6dec4a5fa059870b431da028855b387129ff`
- The Internet Archive has it as `alternateSpider-Manending.mov`. **Download it**
  in Setup gets it from there into `movies/` in the user data folder

`SPIDEY_THOR_ENDING=<path of the file>` turns it on without Setup. Only the
original file works, `platform/movie.cpp` knows it by its size.

`GameFMV_PlayMovie` takes the cinema number (0 to 25), or 0x80 plus the
headline number. Size, length and speed come from the STR sector headers. The
shown headlines are kept in `gSm2HeadlinesSeen` and go into the save when a
level ends.

## Menus

`platform/sm2_shell.cpp` has the title, the main menu, training and the pause
menu, `sm2_gallery.cpp` the lists, viewers and cheats. The first game's code
still does the options, difficulty, level select and the save screens.

- Texts and tables are read from the user's `SLES_036.23` (`sm2_exe.cpp`).
  Without it the menus of the first game are shown.
- In a palette only magenta is a hole, colour 0 is solid black. The first game
  on PC makes a hole of colour 0 too, so `sm2_wad.cpp` changes the palettes of
  each `.psx` file when it is loaded.
- The haze starts as far away as on the rooftops of the first game
  (`renderScene`), and it leaves the painted city in the sky alone.
- Pictures (`*.rle`, `*.bmr`) are 512 x 256 with 15 bit colour. They are drawn
  at twice the size with a filter. On wide screens the sides are filled.
- A costume is a set of textures put into `spidey.psx` in memory
  (`sm2_costume.cpp`). Its powers, or the three of create a spider, are in
  `gSm2Power`.
- `Sm2_MaybeUnlockStuff` has the unlock rules. The bomb sets `gSm2BombBonus`
  (e2m1), the Lizard sets `gSm2LizardBonus` (e5m4).
- Lessons and the records of the challenges are in the save (`sm2_save.h`,
  `sm2_records.cpp`).
- The first headline in the list is not on the disc, so picking it does
  nothing.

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
- Looped sounds play their start once, with the attack, and then only the loop.
- There is no reverb, and none is missing: only the script of `dem4` turns it on,
  and the game never loads that level.
- A paused sound moves on at 100 samples per second instead of standing still.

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
- Not from the original: when there is no target to lock, T, the middle mouse
  button and the right stick put the camera behind Spider-Man.
- The sine table of the PC port is 0.14 percent off. In SM2 mode the exact
  table of the PS1 is used. Without it the first swing of e3m0 is too short.
- See-through faces use the four blends of the PS1.
- Not from the original: when a scene leaves Spider-Man over a deep drop, he is
  put where the skipped scene puts him.
- Not done: the script commands 224, 230, 231, 232, 238, 239 and 244. No level
  on the disc uses them.

## Chapters 1 and 2

- Shocker: `platform/sm2_shocker.cpp`. The bomb of `E2M1` with its four keys:
  `platform/sm2_e2m1bomb.cpp`. The plane of `E2M3`: `platform/sm2_plane.cpp`.
- Thugs are the class of the first game. What the second game adds is in
  `platform/sm2_thug.cpp`: how far they notice the player, the rocket launcher
  (command 225), the thug who runs to a machine gun (command 226) and the keys.
- An object that is pulled with a web sends a signal to its links. `E1M1` needs
  this for the hydrant, one of the three steps before the level can end.
- Command 306 is read and ignored, its only value names no movie.
- `CheckPoint_01` in `E1M2` is set by node 298, but no node starts that one.
  All eight levels restart at their beginning.
- Two changes on purpose. A key is also taken by a player who lands on top of
  it. A last node that runs twice in one tick no longer turns a finished level
  into a lost one.
- A thug warns the next one a while after he was hit, trapped or alarmed (thug
  parameters 15 and 16).

## Chapters 3 and 4

| Object or command | Code |
| --- | --- |
| 318 chopper | `platform/sm2_chopper.cpp` |
| 335 Sandman, 429 and 430 sand walls | `platform/sm2_sandman.cpp` |
| 337 Hammerhead | `platform/sm2_hammerhead.cpp` |
| 352 signal bar of E3M0 | `platform/sm2_e3m0hud.cpp` |
| 315 hostages | `src/hostage.cpp`, the second game has small changes |
| trigger command 237 (one shot at the player) | `platform/sm2_searchlight.cpp` |
| baddy command 0x4721 (coloured ring) | `platform/sm2_ring.cpp` |

`sm2_boss.cpp` has the boss bar and the hit kinds that several bosses share.

- No level places a searchlight (322) or a sniper (323), so both are not done.
- E4M1 counts the hostages with one signal flag, as on the PS1. Two hostages
  freed in the same frame count as one.

For test scripts: a warp skips the command points that show and hide areas.
Touch them in the order a player would, or he falls through a hidden floor and
the level restarts. Look for a second `Executing AUTOEXEC` in the trace.

## Chapter 5: drones, terminals, heat and beams

- `platform/sm2_sentry.cpp`: the flying drone (339), the rolling drone (344),
  the scout (345) and the sentry items (412), module `sentry`.
- `platform/sm2_terminal.cpp`: the computers of `e5m1`, `e5m2` and `e5m4` (420),
  module `terminal`. The texts come from `SLES_036.23`. The one in `e5m4` makes
  the antidote.
- `platform/sm2_thermo.cpp`: the heat of the reactor room (416), module `thermo`.
- `platform/sm2_beams.cpp`: the search laser (421) and the arcs (507).
- The "what if" mode has the Paddle Duel game on the terminal of `e5m1`. The
  first to get 1, 2, 4 or 6 points (kid mode to hard) wins. The same mode gives
  the objects of e1m3, e2m3, e3m3 and e5m4 another model.

## Special webs and the bosses of chapter 5

Everything here was translated from the PS1 code modules. The address of each
function is in its comment.

- `platform/sm2_specweb.cpp`: taser, ice and antidote webs (module `specweb`).
  Only levels that load the models have the power ups: ice in e2m2 and e3m2,
  taser in e5m1, e5m2, e5m3 and e6m1, antidote in e5m4.
- `platform/sm2_lizard.cpp`: the Lizard of e5m4. Only an antidote hit opens his
  armour for a short time, other hits do nothing before that. After 15 antidote
  hits and one minute without other damage he gives up too.
- `platform/sm2_sandman2.cpp`, `sm2_waterpump.cpp`, `sm2_smoke.cpp`: the second
  Sandman of e5m6, the water pump and its sprays. Only a wet Sandman can be
  hurt.
- Trigger faces with bit 0x20000000 react only to impact webs and are never a
  wall (`gSm2ImpactTriggers` in `src/m3dcolij.cpp`).
- When the Lizard throws Spider-Man through the glass door, the trigger zone in
  the door gives the camera back.
- Out of a swing the web shoots only with a direction held, like in the original.
- The PS1 game writes the light of the ice pieces over the light that all objects
  share. Here only the ice gets it.

## Chapter 6

| Object type | Code | PS1 module |
| --- | --- | --- |
| 346 samurai, 347 their machine | `sm2_samurai.cpp` | `samurai`, 0x80540000 |
| 425 bolt that jumps to Spider-Man | `sm2_electroline.cpp` | main program |
| 409 bolts between linked nodes | `sm2_electroline.cpp` | main program |
| 342 Electro, 424 bolt between nodes | `sm2_electro.cpp` | `electro`, 0x80480000 |
| 343 Super Electro | `sm2_selectro.cpp` | `selectro`, 0x805A0000 |

- `e6m2` uses its own camera. It stays in the middle of the tower and Spidey
  runs around it (camera mode 0x14).
- `e6m4`: the two generators of a metal hub have to be broken first. Then a
  bolt that hits the hub makes Super Electro weak. Below half of his health he
  goes to the machine and recharges, until all four generators there are
  broken.
- After `e6m4` the level name is `E6M5_T`. It has no files: the end movie plays
  and the credits (`cred_t`) start.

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
is not implemented. No story, training or challenge level prints one. The demo
level `dem4` has the object types 313 and 317.

## Tests without a player

`SPIDEY_SCRIPT` is a list of `<ms>:<command>` steps, see `platform/fuzz.cpp`.
Each story level was finished once this way: the script hits the enemies, pulls
the switches, sets off trigger nodes and warps to the places that a player has to
reach, and the level then ends by its own script. This does not show that a level is fun or fair to
play by hand.

The game can also be in French and German, see [LANGUAGES.md](LANGUAGES.md).
