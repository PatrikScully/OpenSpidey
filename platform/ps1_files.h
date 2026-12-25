#pragma once

#include "../src/my_types.h"

// The PlayStation version of the first game: the PC game with the character
// models and the movies of the PlayStation disc. On when SPIDEY_PS1_DIR names
// a folder with CD.HED, CD.WAD and CINEMAS/*.STR from that disc. Levels,
// menus, sounds and the save game stay the ones of the PC version.
// See docs/PLAYSTATION_VERSION.md.
//
// Plat_Ps1Dir and PLAT_IS_PS1 are in game_id.h.

// A character file as the game code should see it. Null = use data.pkr.
u8* Ps1_LoadGameFile(const char* name, u32* size);

// 1 while the textures of a file from the disc are being made. Their
// palettes have solid black where the PC ones have a hole.
i32 Ps1_DiscTextures(void);
// The textures of the file are done.
void Ps1_EndFile(void);
// Remembers if the new texture in this slot comes from the disc. The strength
// of a see-through face is in the PC textures, but in the face on the disc.
void Ps1_MarkTexture(i32 slot);
i32 Ps1_IsDiscTexture(i32 slot);

// Path of the PlayStation movie for a movie name of the PC version. Null when
// the disc has no such movie: the PC one plays then, or none (*skip = 1) for
// the logos of the companies that made the PC version.
const char* Ps1_MoviePath(const char* pcName, i32* skip);

// The PC scorpion has its parts in another order. Gives the part of the model
// in use for a PC part number.
u16 Ps1_PartNumber(const char* file, u16 part);
