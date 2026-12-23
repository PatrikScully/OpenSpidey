#pragma once

#include "../src/my_types.h"

// Screen parts for the special webs and the fights of chapter 5. The
// coordinates are the 512 x 240 of the panel code, a smaller z is in front.

void Sm2_DrawTriangle(f32 z, const i32* x, const i32* y, u8 r, u8 g, u8 b);
void Sm2_DrawBar(f32 z, i32 x, i32 y, i32 w, i32 h, u8 r, u8 g, u8 b);
// a loaded picture in its own size
void Sm2_DrawPicture(f32 z, u32 checksum, i32 x, i32 y);

// Everything of this file, once per picture from Panel_Display.
void Sm2_DrawSpecialPanel(void);

// The parts of Panel_Display (0x80072D60) that show the kind of the web:
// the colour of the cartridge and of the web meter.
void Sm2_CartridgeColour(i32 web, u8* r, u8* g, u8* b);
void Sm2_WebMeterColour(i32 web, u8* r, u8* g, u8* b);
