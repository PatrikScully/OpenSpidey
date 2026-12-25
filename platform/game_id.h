#pragma once

#include "../src/my_types.h"

// Which game this process runs. Chosen once at start from SPIDEY_GAME:
// unset or "sm1" = Spider-Man (2000), "sm2" = Enter Electro.
// See docs/ENTER_ELECTRO.md for the install layout and the variables.
#define PLAT_GAME_SM1 1
#define PLAT_GAME_SM2 2

i32 Plat_GameId(void);
#define PLAT_IS_SM2 (Plat_GameId() == PLAT_GAME_SM2)

// Folder with SpideyPC.exe, data.pkr, media.pkr and texture.dat, ending in a
// slash. "" (the current folder) unless SPIDEY_BASE_DIR is set.
const char* Plat_BaseDir(void);

// Folder with the files of the PlayStation disc of the first game, ending in a
// slash, from SPIDEY_PS1_DIR. "" for the PC version and for Enter Electro.
// See ps1_files.h.
const char* Plat_Ps1Dir(void);
#define PLAT_IS_PS1 (Plat_Ps1Dir()[0] != 0)
