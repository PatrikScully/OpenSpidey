#pragma once

#ifndef PLAT_SDL3_EFFECTS_H
#define PLAT_SDL3_EFFECTS_H

#include "../../src/my_types.h"

// Load the shaders. Without OpenGL 3.0 the effects stay off.
void Effects_Init(i32 glMajor);

// The picture inside the window, in real pixels.
void Effects_SetViewport(i32 x, i32 y, i32 width, i32 height);

#endif
