#pragma once

#include "../src/my_types.h"

// The cut level "zart" of the first game, see docs/CUT_LEVEL.md. Its files are
// still in data.pkr, but the script asks for files of dem1 and the pictures on
// the walls are gone. Gives the repaired file, null = use the one in data.pkr.
u8* CutLevel_LoadGameFile(const char* name, u32* size);
