#pragma once

#include "../src/my_types.h"

// Enter Electro's asset archive: CD.HED (index) + CD.WAD (data) in the game
// folder. See docs/ENTER_ELECTRO.md. The disc of the first game has the same
// kind of archive, the PlayStation version reads it from Plat_Ps1Dir(). Names are matched without case.
// Every function is safe to call when the archive is missing (nothing found).

// 1 when both files are there and every entry of the index is inside CD.WAD.
i32 Sm2_WadIsWhole(void);

// 1 and the place inside CD.WAD, or 0. Either pointer may be null.
i32 Sm2_WadFind(const char* name, u32* offset, u32* size);

// Reads up to size bytes of a member, starting at start. Returns the number
// of bytes read, 0 if the member is not there.
u32 Sm2_WadRead(const char* name, u32 start, void* buffer, u32 size);

// The whole member in a new[] buffer (the caller deletes it), or null.
u8* Sm2_WadLoad(const char* name, u32* size);

// The number our code uses for animation anim of a disc model (name without
// the extension). Differs for the models that get animations put back.
u16 Sm2_PcAnimNumber(const char* model, u16 anim);

// Changes the palettes of a PSX file from a PlayStation disc: black is solid
// there, only magenta is a hole.
void Sm2_WadSolidBlack(u8* data, u32 size);

// The file as the game code should see it: chooses between both games and
// adapts the files PC code indexes by number. Null = use data.pkr.
u8* Sm2_LoadGameFile(const char* name, u32* size);
