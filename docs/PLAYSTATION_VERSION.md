# The PlayStation version of Spider-Man (2000)

The first game can show the characters and play the cutscenes of the PlayStation
game. Players choose this in setup, or on the web page. The PC version stays the
default and does not change.

It is the same engine with the PC files. Only these parts come from the disc:

| Part | From the disc |
| --- | --- |
| Characters | all people, enemies and bosses, in levels, cutscenes and viewers |
| Costumes | all of them, built from the PlayStation Spider-Man and his costume textures |
| Movies | all story movies and the Neversoft logo. The logos of Treyarch and Gray Matter are only on PC, so they are skipped |

Levels, menus, fonts, music, voices and sound effects stay the PC ones. Saves
are the same for both versions, so a player can switch at any time.

No file from the disc is ever part of this repository or a release.

## The disc

Only the European disc in English (SLES-02886) works, as a raw BIN/CUE image. The
discs in other languages are for [LANGUAGES.md](LANGUAGES.md). Setup checks
the program on it and installs these files into `games/sm1-ps1` in the user data
folder. The install code is the one of Enter Electro, see
[ENTER_ELECTRO.md](ENTER_ELECTRO.md) for the formats.

| Path | Content |
| --- | --- |
| `SLES_028.86`, `SYSTEM.CNF` | PS1 program, only used to check the disc |
| `CD.HED`, `CD.WAD` | asset archive |
| `CINEMAS/*.STR` | movies, raw 2352 byte sectors |

## How the game is started

The game runs in the folder of the PC game as always. `SPIDEY_PS1_DIR` names
the folder with the files above. Without it the game is the PC version. Enter
Electro ignores it. Code for this version checks `PLAT_IS_PS1`
(`platform/game_id.h`).

In the browser the files are in `/ps1`, and `prepare_assets.py` converts the
movies. The page asks for the version before a new game, see
[WEB_PORT.md](WEB_PORT.md).

## What the code does

`platform/ps1_files.cpp` has a table with the characters. When the game opens
one of these files, it gets the file from `CD.WAD`. Everything else still comes
from `data.pkr`. A few things are different on the disc:

- Black in a palette is solid. In the PC files it is a hole.
- The strength of a see-through face is in the face, not in the texture. The
  renderer remembers which textures came from the disc and uses the PlayStation
  rule for them.
- The parts of the Scorpion have another order, and one texture of his tail has
  another name.
- `lizman2` and `venom2` have fewer animations on the disc than the PC game
  needs. The game takes `lizman` and `venom` there, which have all of them.
- The costumes are not whole files on the disc. They are built from `spidey.psx`
  and the texture file of the costume.

If a movie is missing in the folder, the PC movie plays.
