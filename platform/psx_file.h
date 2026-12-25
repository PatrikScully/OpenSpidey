#pragma once

#include "../src/my_types.h"

// The tables behind the models of a PSX file (models, animations, textures).
// Every function checks the size, so a damaged file finds nothing.
struct SPsxTail
{
	u32 names, numNames;         // checksums of the textures
	u32 pal16, num16;
	u32 pal256, num256;
	u32 textures, numTextures;
};

// Reads a little endian number, 0 when it is outside the file.
u32 Psx_U32(const u8* data, u32 size, u32 p);
i32 Psx_Tail(const u8* data, u32 size, SPsxTail* tail);
// The place of the texture with this checksum, 0 = none
u32 Psx_Texture(const u8* data, u32 size, const SPsxTail* tail, u32 checksum);
// Copies pixels and palette of texture "from" of set over texture "to" of data.
// Both need the same size and number of colours. Returns 0 if they differ.
i32 Psx_CopyTexture(u8* data, u32 size, const SPsxTail* dataTail, u32 to,
		const u8* set, u32 setSize, const SPsxTail* setTail, u32 from);
// The first point (8 bytes each) of a model and the number of points
u32 Psx_ModelPoints(const u8* data, u32 size, u32 model, u32* count);
