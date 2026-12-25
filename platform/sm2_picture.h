#pragma once

#include "../src/my_types.h"

// Full screen pictures of Enter Electro (the RLE and BMR files of the disc)
// and the background of its menus, as textures of the PC renderer.

// Loads a picture file, "titlepe.bmr" or a *pe.rle. Returns a texture id, or
// -1 when the file is missing or broken.
i32 Sm2_PictureLoad(const char* name);
void Sm2_PictureFree(i32* id);
// Puts the picture of such a file into a texture that the game has already.
void Sm2_PictureReplace(i32 id, const u8* data, u32 size);
// Draws it over the whole menu screen (512 x 240). tint 128 is normal.
void Sm2_PictureDraw(i32 id, i32 tint);

// The red web background, put together from the eight pieces in the disc's
// shell.psx. Loaded with the shell, one copy.
void Sm2_BackgroundLoad(void);
void Sm2_BackgroundFree(void);
// 1 when it was drawn, 0 when the caller has to draw its own background.
i32 Sm2_BackgroundDraw(void);
