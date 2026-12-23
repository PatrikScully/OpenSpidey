#pragma once

#ifndef PLAT_SDL3_EFFECTS_H
#define PLAT_SDL3_EFFECTS_H

#include "../../src/my_types.h"

// Load the shaders. Without OpenGL 3.0 the effects stay off.
void Effects_Init(i32 glMajor);

// The picture inside the window, in real pixels.
void Effects_SetViewport(i32 x, i32 y, i32 width, i32 height);

// Solid polys, three points for every triangle. The characters throw shadows
// on all the others. The game moves the depth of many world polys to sort
// them, so the shadows work with the real distance from rhw.
struct SShadowPoint
{
	f32 x, y, depth, rhw;	// as the game gave them
	f32 viewX, viewY;		// 0 in the middle of the picture, 0.5 right and top
	bool player;			// Spider-Man, whose feet do not reach the ground
};
void Effects_AddShadowPoint(const SShadowPoint& point, bool caster);

// Soft smoke: the fan drawn between these two fades close to surfaces.
// modulate: the texture alpha is multiplied with the vertex alpha.
bool Effects_BeginSmoke(bool textured, bool modulate);
void Effects_EndSmoke(void);

// Smoother light from gPlatSmooth. Begin returns false when there is none, and
// puts the normal drawing back after a fan that had it.
bool Effects_BeginSmooth(bool textured, bool modulate);
void Effects_SmoothVertex(i32 index, f32 rhw);
void Effects_EndSmooth(void);

#endif
