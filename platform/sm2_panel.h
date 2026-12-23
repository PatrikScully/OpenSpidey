#pragma once

#include "../src/my_types.h"

// Screen parts that only Enter Electro has. Coordinates are the 512 x 240 of
// the panel code.

// height of the black bars of a scene, 0 during play
#define G_SCENE_BARS (*reinterpret_cast<i32*>(0x0060F76C))

// Called once per picture by Panel_Display.
void Sm2_PanelDisplay(void);

// A picture of the panel animation "Sp".
void Sm2_DrawPanelFrame(i32 index, i32 x, i32 y, f32 depth);

// Copies a text of the program SLES_036.23. address is the place of a pointer
// to it. Returns out, which is empty if the text cannot be read.
const char* Sm2_ExeText(u32 address, char* out, i32 size);
